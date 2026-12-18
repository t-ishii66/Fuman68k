#!/usr/bin/env python3
"""Fetch pinned Canna source and build its local MC68000 converter and console FEP.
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
import time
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


def bounded_cache_source(original):
    """Adapt one verified upstream call, leaving the fetched source unchanged."""
    before=b'_RkInitialize(ddhome, 512*10)'
    after=b'_RkInitialize(ddhome, 512)'
    if original.count(before)!=1:
        raise ValueError('Canna cache initialization source changed')
    return original.replace(before,after)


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
        context_source=stage/'context.c'
        context_source.write_bytes(bounded_cache_source((source/'lib/RK/context.c').read_bytes()))
        modifications={'lib/RK/context.c':dict(
            original_sha256=source_hashes['lib/RK/context.c'],
            compiled_sha256=sha(context_source),
            description='Bound dictionary cache to 512 entries instead of 5120')}
        for name in RK:
            unit=context_source if name=='context' else source/'lib/RK'/(name+'.c')
            subprocess.run([compiler, *flags, '-I'+str(source/'lib/RK'), *redirects, '-c', str(unit),
                            '-o', str(stage/(name+'.o'))], check=True, env=env)
        ar = str(sdk / 'm68k-xelf-ar') if sdk else 'm68k-xelf-ar'
        subprocess.run([ar, 'rcs', str(stage/'libRK.a'),
                        *[str(stage/(name+'.o')) for name in RK]], check=True, env=env)
        subprocess.run([compiler, *flags, str(ROOT/'userland/canna/check.c'),
                        str(ROOT/'userland/canna/files.c'),
                        str(stage/'libRK.a'), '-Wl,--gc-sections', '-o',str(stage/'CANCHK.X')],check=True, env=env)
        subprocess.run([compiler, *flags, '-Wall', '-Wextra', '-Werror',
                        str(ROOT/'userland/canna/input.c'),str(ROOT/'userland/canna/text.c'),
                        str(ROOT/'userland/canna/files.c'),str(ROOT/'userland/canna/compose.c'),
                        str(ROOT/'userland/canna/service.c'),str(stage/'libRK.a'),
                        '-Wl,--gc-sections','-o',str(stage/'CANNA.X')],check=True,env=env)
        notices = stage / 'LICENSES'
        notices.mkdir()
        for name, relative in [('Canna-COPYRIGHT.txt','COPYRIGHT'),
                               ('Pubdic-COPYRIGHT.txt','dic/ideo/pubdic/COPYRIGHT')]:
            shutil.copyfile(source/relative,notices/name)
        (stage/'manifest.json').write_text(json.dumps(dict(version='3.8p1',url=URL,
            recipe_sha256=sha(Path(__file__)),
            fep_abi_sha256=sha(ROOT/'src/fep_bridge.h'),
            archive_sha256=DIGEST,engine_sources=['lib/RK/'+n+'.c' for n in RK],
            source_hashes=source_hashes,source_modifications=modifications,
            adapter_hashes={name:sha(ROOT/'userland/canna'/name)
                            for name in ('check.c','cannaconf.h','files.c','files.h','input.c','text.c','text.h','compose.c','compose.h','service.c','service.h','service_start.h')},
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
    source_root=OUT/'source'
    if source_root.is_symlink():
        raise ValueError('Upstream source must not be a symlink')
    expected=set()
    with tarfile.open(OUT/'Canna38p1.tar.xz','r:*') as upstream:
        for member in upstream.getmembers():
            if not member.isfile():
                continue
            relative=PurePosixPath(member.name).relative_to('Canna38p1')
            expected.add(str(relative))
            source=source_root/str(relative)
            original=upstream.extractfile(member).read()
            if source.is_symlink() or sha(source)!=hashlib.sha256(original).hexdigest():
                raise ValueError('Upstream source changed: '+str(relative))
    actual=set()
    for path in source_root.rglob('*'):
        if path.is_symlink() or not (path.is_file() or path.is_dir()):
            raise ValueError('Unsupported upstream source member: '+str(path))
        if path.is_file():actual.add(path.relative_to(source_root).as_posix())
    if actual!=expected:
        raise ValueError('Upstream source file inventory changed')


STANDARD_FILES={
    'BIN/CANNA.X','SHARE/IME/CANNA/FUZOKUGO.CBD','SHARE/IME/CANNA/IROHA.CBD',
    'SHARE/IME/CANNA/IROHA.CLD','SHARE/IME/CANNA/DICS.DIR',
    'LICENSES/CANNA.TXT','LICENSES/PUBDIC.TXT','LICENSES/NEWLIB.TXT',
    'LICENSES/SDK-BSD.TXT','LICENSES/GCC-GPL.TXT','LICENSES/GCC-RT.TXT',
    'LICENSES/FUMAN.TXT','README.txt','MANIFEST.TXT'}
STANDARD_DIRS={'BIN','SHARE','SHARE/IME','SHARE/IME/CANNA','SHARE/IME/USER',
               'SHARE/IME/GROUP','LICENSES'}
NOTICE_SOURCES={'Canna-COPYRIGHT.txt':'COPYRIGHT',
                'Pubdic-COPYRIGHT.txt':'dic/ideo/pubdic/COPYRIGHT'}


def notices_match(target,manifest):
    for name,source in NOTICE_SOURCES.items():
        path=target/'LICENSES'/name
        if (path.is_symlink() or not path.is_file() or
            sha(path)!=manifest.get('source_hashes',{}).get(source)):
            return False
    return True


def package_inventory_matches(folder,manifest,with_diagnostic=False):
    if folder.is_symlink() or not folder.is_dir():
        return False
    files,dirs=set(),set()
    for path in folder.rglob('*'):
        if path.is_symlink() or not (path.is_file() or path.is_dir()):
            return False
        (files if path.is_file() else dirs).add(path.relative_to(folder).as_posix())
    expected=set(manifest.get('files',{}))|{'MANIFEST.TXT'}
    required=STANDARD_FILES | ({'BIN/CANCHK.X'} if with_diagnostic else set())
    return files==expected==required and dirs==STANDARD_DIRS


def distribution_licenses():
    paths=[ROOT/'LICENSE',*sorted((ROOT/'LICENSES').glob('*.txt'))]
    return {str(path.relative_to(ROOT)):sha(path) for path in paths}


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
    if not notices_match(target,manifest):
        raise ValueError('Canna notices do not match the pinned source')
    generation=json.loads((dictionaries/'generation.json').read_text())
    for name,entry in generation['generated'].items():
        if sha(dictionaries/name) != entry['sha256']:
            raise ValueError('Generated dictionary changed: '+name)
    dest=OUT/('package-diagnostic' if with_diagnostic else 'package')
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
            'Canna 3.8p1 Japanese conversion and console FEP for Fuman68k.\n'
            'CANNA --install enables a console FEP; CONFIG.SYS PROCESS is required.\n'
            'Ctrl+Space toggles Japanese input. Space converts; Enter confirms.\n'
            'CANNA --status queries it; --remove stops it and discards pending input.\n'
            'Engine modification: dictionary cache 512 entries (upstream 5120).\n'
            'No canuum or network server is included.\n'
            'Copy BIN and SHARE to a disposable disk with sufficient space.\n'
            'Run A:\\BIN\\CANNA.X nihongo, or run without romaji to select candidates.\n'
            'Use -d B:\\SHARE\\IME when the dictionaries are on drive B.\n'
            'Use -o NEW.TXT to write confirmed Shift-JIS text (file must not exist).\n'
            'No learning. The no-argument command retains standalone input mode.\n'
            'Retain LICENSES, README and manifest when redistributing this package.\n'
            'Upstream: '+URL+'\n')
        (stage/'MANIFEST.TXT').write_text(json.dumps(dict(
            engine=manifest,dictionaries=generation,
            distribution_licenses=distribution_licenses(),
            files={str(p.relative_to(stage)):sha(p) for p in sorted(stage.rglob('*')) if p.is_file()}),indent=2)+'\n')
        stage.rename(dest)
    print('Packaged optional Canna input command:',dest)


def ensure(sdk,host_cc,archive=None,with_diagnostic=False):
    """Prepare the standard-image bundle, reusing verified successful output."""
    if archive is not None:
        if sha(archive) != DIGEST:
            raise ValueError('Canna archive SHA-256 mismatch')
        OUT.mkdir(parents=True,exist_ok=True)
        cached=OUT/'Canna38p1.tar.xz'
        if (OUT/'source').exists() and archive.resolve()!=cached.resolve():
            shutil.copyfile(archive,cached)
    if not (OUT/'source').exists():
        fetch(archive)
    verify_source_tree()

    def read_json(path):
        try:
            return json.loads(path.read_text())
        except (OSError,ValueError):
            return {}

    def valid_files(folder,files):
        return bool(files) and all((folder/name).is_file() and sha(folder/name)==digest
                                   for name,digest in files.items())

    def preserve(folder):
        if folder.exists():
            history=OUT/'previous'
            history.mkdir(exist_ok=True)
            folder.rename(history/(folder.name+'-'+str(time.time_ns())))

    target=OUT/'target'
    manifest=read_json(target/'manifest.json')
    adapters=manifest.get('adapter_hashes',{})
    matches=(manifest.get('recipe_sha256')==sha(Path(__file__)) and
             manifest.get('fep_abi_sha256')==sha(ROOT/'src/fep_bridge.h') and
             notices_match(target,manifest) and
             bool(adapters) and all((ROOT/'userland/canna'/name).is_file() and
                 sha(ROOT/'userland/canna'/name)==digest for name,digest in adapters.items()) and
             valid_files(target,{'CANNA.X':manifest.get('input_executable_sha256',''),
                                 'CANCHK.X':manifest.get('executable_sha256','')}))
    if not matches:
        preserve(target)
        build(sdk)
    dictionaries=OUT/'dictionaries'
    generation=read_json(dictionaries/'generation.json')
    if (generation.get('recipe_sha256')!=sha(Path(__file__).with_name('canna_dictionary.py')) or
        not valid_files(dictionaries,{name:value['sha256'] for name,value in generation.get('generated',{}).items()})):
        from canna_dictionary import build_dictionaries
        preserve(dictionaries)
        build_dictionaries(OUT/'source',dictionaries,host_cc)
    bundle=OUT/('package-diagnostic' if with_diagnostic else 'package')
    bundled=read_json(bundle/'MANIFEST.TXT')
    if (bundled.get('engine')!=read_json(target/'manifest.json') or
        bundled.get('dictionaries')!=read_json(dictionaries/'generation.json') or
        bundled.get('distribution_licenses')!=distribution_licenses() or
        not package_inventory_matches(bundle,bundled,with_diagnostic) or
        not valid_files(bundle,bundled.get('files',{}))):
        preserve(bundle)
        package(with_diagnostic)
    print('Ready Canna package:',bundle)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action',choices=['fetch','build','dictionaries','package','ensure'])
    parser.add_argument('--archive',type=Path)
    parser.add_argument('--sdk-bin',type=Path)
    parser.add_argument('--host-cc',default='cc')
    parser.add_argument('--with-diagnostic',action='store_true')
    args=parser.parse_args()
    try:
        if args.action=='fetch': fetch(args.archive)
        elif args.action=='build': build(args.sdk_bin)
        elif args.action=='package': package(args.with_diagnostic)
        elif args.action=='ensure': ensure(args.sdk_bin,args.host_cc,args.archive,args.with_diagnostic)
        else:
            from canna_dictionary import build_dictionaries
            verify_source_tree()
            build_dictionaries(OUT/'source',OUT/'dictionaries',args.host_cc)
    except (ValueError,OSError,subprocess.CalledProcessError,tarfile.TarError) as exc:
        parser.exit(1,str(exc)+'\n')


if __name__=='__main__':
    main()
