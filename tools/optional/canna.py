#!/usr/bin/env python3
"""Fetch pinned optional Canna source and build its local MC68000 input command.
Upstream source stays in ignored build output. Does not modify disk images.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import tarfile
import tempfile
import urllib.request

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'build/optional/canna'
URL = 'https://github.com/canna-input/canna/releases/download/release-3.8p1/Canna38p1.tar.xz'
DIGEST = '7070f35868b0bda17ea111a0356ba5f7a858e7f357734bcd76701675dcd24028'
RK = 'tempdic permdic dicsw ngram bun context nword ncache dic util kana bits dd fq'.split()


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fetch(archive=None):
    OUT.mkdir(parents=True, exist_ok=True)
    cached = OUT / 'Canna38p1.tar.xz'
    if archive:
        if sha(archive) != DIGEST:
            raise ValueError('Canna archive SHA-256 mismatch')
        if archive.resolve() != cached.resolve():
            shutil.copyfile(archive, cached)
    elif not cached.exists():
        with tempfile.NamedTemporaryFile(dir=OUT, delete=False) as tmp:
            pending = Path(tmp.name)
            try:
                with urllib.request.urlopen(URL, timeout=60) as response:
                    shutil.copyfileobj(response, tmp)
                tmp.close()
                if sha(pending) != DIGEST:
                    raise ValueError('Canna archive SHA-256 mismatch')
                pending.replace(cached)
            finally:
                pending.unlink(missing_ok=True)
    if sha(cached) != DIGEST:
        raise ValueError('Canna archive SHA-256 mismatch')
    dest = OUT / 'source'
    if dest.exists():
        raise ValueError('Source already exists; use build or a fresh build directory')
    # Detect compression; pinned asset is a plain tar despite its suffix.
    with tempfile.TemporaryDirectory(dir=OUT) as work:
        stage = Path(work)
        with tarfile.open(cached, 'r:*') as archive_file:
            for member in archive_file.getmembers():
                path = PurePosixPath(member.name)
                if (path.is_absolute() or '..' in path.parts or not path.parts or
                        path.parts[0] != 'Canna38p1' or not (member.isdir() or member.isfile())):
                    raise ValueError('Unsafe archive member: ' + member.name)
                target = stage.joinpath(*path.parts)
                if member.isdir():
                    target.mkdir(parents=True, exist_ok=True)
                else:
                    target.parent.mkdir(parents=True, exist_ok=True)
                    with archive_file.extractfile(member) as src, target.open('wb') as dst:
                        shutil.copyfileobj(src, dst)
        (stage / 'Canna38p1').rename(dest)
    print('Verified Canna 3.8p1 source:', dest)


def build(sdk):
    source = OUT / 'source'
    if not source.is_dir() or sha(OUT / 'Canna38p1.tar.xz') != DIGEST:
        raise ValueError('Run fetch first with the pinned archive')
    sdk = sdk.resolve() if sdk else None
    env = os.environ.copy()
    if sdk:
        env['PATH'] = str(sdk) + os.pathsep + env.get('PATH', '')
    inputs = ['lib/RK/'+n+'.c' for n in RK] + [
        'lib/RK/RK.h', 'lib/RK/RKintern.h', 'canna/sysdep.h',
        'canna/jrkanji.h', 'canna/keydef.h', 'canna/mfdef.h',
        'canna/ccompat.h', 'canna/patchlevel.h', 'lib/RKindep/cfuncs.h',
        'COPYRIGHT', 'dic/ideo/pubdic/COPYRIGHT']
    source_hashes = {name: sha(source/name) for name in inputs}
    with tarfile.open(OUT/'Canna38p1.tar.xz', 'r:*') as upstream:
        for name in inputs:
            original = upstream.extractfile('Canna38p1/'+name).read()
            if hashlib.sha256(original).hexdigest() != source_hashes[name]:
                raise ValueError('Upstream source changed: '+name)
    compiler = str(sdk / 'm68k-xelf-gcc') if sdk else 'm68k-xelf-gcc'
    with tempfile.TemporaryDirectory(dir=OUT) as work:
        stage = Path(work)
        inc = stage / 'include'
        (inc / 'canna').mkdir(parents=True)
        for name in ('sysdep.h', 'jrkanji.h', 'keydef.h', 'mfdef.h'):
            shutil.copyfile(source / 'canna' / name, inc / 'canna' / name)
        shutil.copyfile(source / 'lib/RK/RK.h', inc / 'canna/RK.h')
        (inc / 'canna/pubconf.h').write_text('#define CANNA_HAVE_STDINT_H 1\n#define CANNA_HAVE_INT32_T 1\n')
        flags = ['-m68000', '-Os', '-funsigned-char', '-fno-strict-aliasing',
                 '-ffunction-sections', '-fdata-sections', '-Werror=implicit-function-declaration',
                 '-I'+str(inc), '-I'+str(ROOT/'userland/canna'),
                 '-I'+str(source/'canna'), '-I'+str(source/'lib')]
        redirects = ['-D'+name+'(...)=fcan_'+name+'(__VA_ARGS__)' for name in
                     ('open','creat','fopen','stat','mkdir','chmod','unlink','rename')]
        for name in RK:
            subprocess.run([compiler, *flags, *redirects, '-c', str(source/'lib/RK'/(name+'.c')),
                            '-o', str(stage/(name+'.o'))], check=True, env=env)
        ar = str(sdk / 'm68k-xelf-ar') if sdk else 'm68k-xelf-ar'
        subprocess.run([ar, 'rcs', str(stage/'libRK.a'),
                        *[str(stage/(name+'.o')) for name in RK]], check=True, env=env)
        subprocess.run([compiler, *flags, str(ROOT/'userland/canna/check.c'),
                        str(ROOT/'userland/canna/files.c'),
                        str(stage/'libRK.a'), '-Wl,--gc-sections', '-o',str(stage/'CANCHK.X')],check=True, env=env)
        subprocess.run([compiler, *flags, '-Wall', '-Wextra', '-Werror',
                        str(ROOT/'userland/canna/input.c'),str(ROOT/'userland/canna/text.c'),
                        str(ROOT/'userland/canna/files.c'),str(stage/'libRK.a'),
                        '-Wl,--gc-sections','-o',str(stage/'CANNA.X')],check=True,env=env)
        notices = stage / 'LICENSES'
        notices.mkdir()
        for name, relative in [('Canna-COPYRIGHT.txt','COPYRIGHT'),
                               ('Pubdic-COPYRIGHT.txt','dic/ideo/pubdic/COPYRIGHT')]:
            shutil.copyfile(source/relative,notices/name)
        (stage/'manifest.json').write_text(json.dumps(dict(version='3.8p1',url=URL,
            archive_sha256=DIGEST,engine_sources=['lib/RK/'+n+'.c' for n in RK],
            source_hashes=source_hashes,
            adapter_hashes={name:sha(ROOT/'userland/canna'/name)
                            for name in ('check.c','cannaconf.h','files.c','files.h','input.c','text.c','text.h')},
            executable_sha256=sha(stage/'CANCHK.X'),
            input_executable_sha256=sha(stage/'CANNA.X'),
            canuum_included=False,dictionaries_built=False),indent=2)+'\n')
        dest = OUT/'target'
        if dest.exists():
            raise ValueError('Target exists; preserve it before rebuilding')
        stage.rename(dest)
    print('Built input command:', dest/'CANNA.X')


def verify_source_tree():
    if sha(OUT/'Canna38p1.tar.xz') != DIGEST:
        raise ValueError('Canna archive SHA-256 mismatch')
    with tarfile.open(OUT/'Canna38p1.tar.xz','r:*') as upstream:
        for member in upstream.getmembers():
            if not member.isfile():
                continue
            relative=PurePosixPath(member.name).relative_to('Canna38p1')
            source=OUT/'source'/str(relative)
            original=upstream.extractfile(member).read()
            if source.is_symlink() or sha(source)!=hashlib.sha256(original).hexdigest():
                raise ValueError('Upstream source changed: '+str(relative))


def package(with_diagnostic=False):
    target=OUT/'target'
    dictionaries=OUT/'dictionaries'
    if not (target/'manifest.json').is_file() or not (dictionaries/'generation.json').is_file():
        raise ValueError('Run build and dictionaries first')
    manifest=json.loads((target/'manifest.json').read_text())
    if sha(target/'CANCHK.X') != manifest['executable_sha256']:
        raise ValueError('Target executable changed')
    if sha(target/'CANNA.X') != manifest['input_executable_sha256']:
        raise ValueError('Input executable changed')
    generation=json.loads((dictionaries/'generation.json').read_text())
    for name,entry in generation['generated'].items():
        if sha(dictionaries/name) != entry['sha256']:
            raise ValueError('Generated dictionary changed: '+name)
    dest=OUT/'package'
    if dest.exists():
        raise ValueError('Package exists; preserve it before rebuilding')
    with tempfile.TemporaryDirectory(dir=OUT) as work:
        stage=Path(work)
        (stage/'BIN').mkdir()
        home=stage/'SHARE/IME'
        for name in ('CANNA','USER','GROUP'):
            (home/name).mkdir(parents=True)
        if with_diagnostic:
            shutil.copyfile(target/'CANCHK.X',stage/'BIN/CANCHK.X')
        shutil.copyfile(target/'CANNA.X',stage/'BIN/CANNA.X')
        for name,relative in [('FUZOKUGO.CBD','grammar/fuzokugo.cbd'),
                              ('IROHA.CBD','words/iroha.cbd'),('IROHA.CLD','words/iroha.cld'),
                              ('DICS.DIR','words/dics.dir')]:
            shutil.copyfile(dictionaries/relative,home/'CANNA'/name)
        (stage/'LICENSES').mkdir()
        for name,short in [('Canna-COPYRIGHT.txt','CANNA.TXT'),('Pubdic-COPYRIGHT.txt','PUBDIC.TXT')]:
            shutil.copyfile(target/'LICENSES'/name,stage/'LICENSES'/short)
        for name,short in [('COPYING.NEWLIB-4.5.0.20241231.txt','NEWLIB.TXT'),
                           ('elf2x68k-src-LICENSE.txt','SDK-BSD.TXT'),
                           ('GCC-13.4.0-COPYING3.txt','GCC-GPL.TXT'),
                           ('GCC-13.4.0-COPYING.RUNTIME.txt','GCC-RT.TXT')]:
            shutil.copyfile(ROOT/'LICENSES'/name,stage/'LICENSES'/short)
        shutil.copyfile(ROOT/'LICENSE',stage/'LICENSES/FUMAN.TXT')
        (stage/'README.txt').write_text(
            'Optional Canna 3.8p1 standalone Japanese conversion for Fuman68k.\n'
            'Not a system-wide input method. No canuum or network server is included.\n'
            'Copy BIN and SHARE to a disposable disk with sufficient space.\n'
            'Run A:\\BIN\\CANNA.X nihongo, or run without romaji to select candidates.\n'
            'Use -d B:\\SHARE\\IME when the dictionaries are on drive B.\n'
            'Use -o NEW.TXT to write confirmed Shift-JIS text (file must not exist).\n'
            'No learning. This is a standalone command, not a system-wide FEP.\n'
            'Retain LICENSES, README and manifest when redistributing this package.\n'
            'Upstream: '+URL+'\n')
        (stage/'MANIFEST.TXT').write_text(json.dumps(dict(
            engine=manifest,dictionaries=generation,
            files={str(p.relative_to(stage)):sha(p) for p in sorted(stage.rglob('*')) if p.is_file()}),indent=2)+'\n')
        stage.rename(dest)
    print('Packaged optional Canna input command:',dest)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action',choices=['fetch','build','dictionaries','package'])
    parser.add_argument('--archive',type=Path)
    parser.add_argument('--sdk-bin',type=Path)
    parser.add_argument('--host-cc',default='cc')
    parser.add_argument('--with-diagnostic',action='store_true')
    args=parser.parse_args()
    try:
        if args.action=='fetch': fetch(args.archive)
        elif args.action=='build': build(args.sdk_bin)
        elif args.action=='package': package(args.with_diagnostic)
        else:
            from canna_dictionary import build_dictionaries
            verify_source_tree()
            build_dictionaries(OUT/'source',OUT/'dictionaries',args.host_cc)
    except (ValueError,OSError,subprocess.CalledProcessError,tarfile.TarError) as exc:
        parser.exit(1,str(exc)+'\n')


if __name__=='__main__':
    main()
