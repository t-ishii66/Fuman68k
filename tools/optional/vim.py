#!/usr/bin/env python3
"""Build the selected Vim 3.0/x68.7 port with the public MC68000 SDK.

Original archives are checksum pinned. The old distributed executable is never
extracted or linked. Generated programs, sources and notices stay under build/.
"""
import argparse
import ctypes as C
import ctypes.util
import gzip
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tarfile
import tempfile
import time
import urllib.request

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'build/optional/vim'
ADAPTER = ROOT / 'userland/vim'
UPSTREAM_URL = 'https://ftp.nluug.nl/pub/vim/unix/vim-3.0.tar.gz'
UPSTREAM_SHA256 = 'cbeb6db48cad09c7ae3706fa9510669bee5b17d39033727e8453c4a9afce061f'
PORT_URL = 'https://ftp.vector.co.jp/05/21/2508/vim3x687.lzh'
PORT_PAGE = 'https://www.vector.co.jp/download/file/x68/writing/fh052129.html'
PORT_SHA256 = '5cb85d44370b91293dce3aeff1ea0f5ed50e4e3c98c389e5e080d53670bfce33'
PORT_SOURCE_SHA256 = '4c44cdb230a3407f65143bbb0fef7d69c198232b0eb082a44a9e04c354c44bef'
UNITS = ('alloc buffer charset cmdcmds cmdline csearch digraph edit fileio '
         'getchar help linefunc main mark memfile memline message misccmds normal '
         'ops param quickfix regexp regsub screen search tag term undo window '
         'human kanji version newlib_compat fc_gas').split()
RAW_NOTICES = {
    'UGANDA.TXT': 'uganda.txt', 'VIMREAD.TXT': 'README',
    'VIMPORT.TXT': 'VimX68K.doc', 'VIMDIFF.TXT': 'vim3kanji.doc',
}
RUNTIME_NOTICES = {
    'SDK-BSD.TXT': 'elf2x68k-src-LICENSE.txt',
    'NEWLIB.TXT': 'COPYING.NEWLIB-4.5.0.20241231.txt',
    'GCC-GPL.TXT': 'GCC-13.4.0-COPYING3.txt',
    'GCC-RT.TXT': 'GCC-13.4.0-COPYING.RUNTIME.txt',
}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_json(path):
    try:
        return json.loads(path.read_text())
    except (OSError, ValueError):
        return {}


def inventory(folder, exclude=()):
    return {str(p.relative_to(folder)): sha(p) for p in sorted(folder.rglob('*'))
            if p.is_file() and str(p.relative_to(folder)) not in exclude}


def valid_inventory(folder, files):
    return bool(files) and all((folder / n).is_file() and sha(folder / n) == h
                               for n, h in files.items())


def preserve(path):
    if path.exists():
        previous = OUT / 'previous'
        previous.mkdir(parents=True, exist_ok=True)
        destination = previous / (path.name + '-' + str(time.time_ns()))
        path.rename(destination)


def fetch_one(name, url, digest, supplied=None):
    OUT.mkdir(parents=True, exist_ok=True)
    cached = OUT / name
    if supplied:
        if sha(supplied) != digest:
            raise ValueError(name + ': archive SHA-256 mismatch')
        if supplied.resolve() != cached.resolve():
            shutil.copyfile(supplied, cached)
    elif not cached.exists():
        with tempfile.NamedTemporaryFile(dir=OUT, delete=False) as stream:
            pending = Path(stream.name)
            try:
                # Vector's official download link expects a browser-style
                # request from its public download page.
                request = urllib.request.Request(url, headers={
                    'User-Agent': 'Mozilla/5.0 Fuman68k-source-builder',
                    'Referer': PORT_PAGE if name.endswith('.lzh') else UPSTREAM_URL,
                })
                with urllib.request.urlopen(request, timeout=60) as response:
                    shutil.copyfileobj(response, stream)
                stream.close()
                if sha(pending) != digest:
                    raise ValueError(name + ': downloaded archive SHA-256 mismatch')
                pending.replace(cached)
            finally:
                pending.unlink(missing_ok=True)
    if sha(cached) != digest:
        raise ValueError(name + ': cached archive SHA-256 mismatch')
    return cached


def fetch(upstream=None, port=None):
    return (fetch_one('vim-3.0.tar.gz', UPSTREAM_URL, UPSTREAM_SHA256, upstream),
            fetch_one('vim3x687.lzh', PORT_URL, PORT_SHA256, port))


def lha_selected(archive, wanted):
    """Read selected source/notice entries through the Ubuntu libarchive ABI."""
    library = ctypes.util.find_library('archive')
    if not library:
        raise ValueError('Vim LZH source requires libarchive; install libarchive-dev')
    lib = C.CDLL(library)
    def function(name, result, arguments):
        fn = getattr(lib, name)
        fn.restype, fn.argtypes = result, arguments
        return fn
    new = function('archive_read_new', C.c_void_p, [])
    release = function('archive_read_free', C.c_int, [C.c_void_p])
    read = new()
    if not read:
        raise ValueError('Cannot allocate archive reader')
    result = {}
    try:
        for name in ('archive_read_support_filter_all', 'archive_read_support_format_all'):
            if function(name, C.c_int, [C.c_void_p])(read) != 0:
                raise ValueError('Cannot enable archive source reader')
        opened = function('archive_read_open_filename', C.c_int,
                          [C.c_void_p, C.c_char_p, C.c_size_t])
        if opened(read, os.fsencode(archive), 10240) != 0:
            raise ValueError('Cannot read source archive ' + str(archive))
        next_header = function('archive_read_next_header', C.c_int,
                               [C.c_void_p, C.POINTER(C.c_void_p)])
        pathname = function('archive_entry_pathname', C.c_char_p, [C.c_void_p])
        size = function('archive_entry_size', C.c_longlong, [C.c_void_p])
        symlink = function('archive_entry_symlink', C.c_char_p, [C.c_void_p])
        hardlink = function('archive_entry_hardlink', C.c_char_p, [C.c_void_p])
        data = function('archive_read_data', C.c_ssize_t,
                        [C.c_void_p, C.c_void_p, C.c_size_t])
        while True:
            entry = C.c_void_p()
            status = next_header(read, C.byref(entry))
            if status == 1:
                break
            if status != 0:
                raise ValueError('Malformed LZH source header')
            name = pathname(entry).decode('cp932').replace('\\', '/')
            path = PurePosixPath(name)
            if path.is_absolute() or '..' in path.parts or symlink(entry) or hardlink(entry):
                raise ValueError('Unsafe LZH source member')
            if name not in wanted:
                continue  # In particular, never extract the old vim.x.
            if name in result or not 0 <= size(entry) <= 2_000_000:
                raise ValueError('Duplicate or oversized LZH source member')
            body = bytearray()
            while True:
                buffer = C.create_string_buffer(65536)
                count = data(read, buffer, len(buffer))
                if count < 0:
                    raise ValueError('Malformed LZH source data')
                if not count:
                    break
                body.extend(buffer.raw[:count])
                if len(body) > 2_000_000:
                    raise ValueError('Oversized LZH source data')
            if len(body) != size(entry):
                raise ValueError('LZH source size mismatch')
            result[name] = bytes(body)
    finally:
        release(read)
    if set(result) != set(wanted):
        raise ValueError('Source archive is missing required members')
    return result


def dos_output_option(original):
    """The published Human -d case accidentally consumes the following argv.
    Move it out of the options-with-an-argument switch, preserving its action.
    """
    old = (b"\t\t/*\tcase 'd':\t\tThis is ignored as it is handled in check_win() */\n"
           b"#if defined(HUMAN) && !defined(KOWIN)\n\t\t\tcase 'd':\n"
           b"\t\t\t{ extern Stdout; Stdout= 1; }\n#endif\n")
    anchor = b"\t\tcase 'x':\n"
    if original.count(old) != 1 or original.count(anchor) != 1:
        raise ValueError('Published Human -d option source changed')
    fixed = original.replace(old, b'')
    replacement = (b"#if defined(HUMAN) && !defined(KOWIN)\n\t\tcase 'd':\n"
                   b"\t\t\t{ extern int Stdout; Stdout=1; }\n\t\t\tbreak;\n#endif\n\n")
    return fixed.replace(anchor, replacement + anchor)


def prepare(stage, upstream, port, legacy=False):
    source = stage / 'source'
    with tarfile.open(upstream, 'r:*') as archive:
        total = 0
        for member in archive.getmembers():
            path = PurePosixPath(member.name)
            if (path.is_absolute() or '..' in path.parts or not path.parts or
                    path.parts[0] != 'vim' or not (member.isdir() or member.isfile())):
                raise ValueError('Unsafe upstream Vim source member')
            destination = source.joinpath(*path.parts[1:])
            if member.isdir():
                destination.mkdir(parents=True, exist_ok=True)
            else:
                total += member.size
                if not 0 <= member.size <= 2_000_000 or total > 20_000_000:
                    raise ValueError('Oversized upstream Vim source')
                destination.parent.mkdir(parents=True, exist_ok=True)
                with archive.extractfile(member) as src, destination.open('wb') as dst:
                    shutil.copyfileobj(src, dst)
    outer = lha_selected(port, {'README', 'uganda.txt', 'VimX68K.doc',
                                'vim.hlp', 'vim3kanji.lzh'})
    nested = stage / 'vim3kanji.lzh'
    nested.write_bytes(outer.pop('vim3kanji.lzh'))
    if sha(nested) != PORT_SOURCE_SHA256:
        raise ValueError('Author source archive SHA-256 mismatch')
    port_files = lha_selected(nested, {'vim3kanji.dif', 'vim3kanji.doc',
                                      'human.c', 'human.h', 'kanji.c', 'kanji.h',
                                      'fc.s', 'mtm_conf.c'})
    originals = stage / 'author'
    originals.mkdir()
    for name, body in {**outer, **port_files}.items():
        (originals / name).write_bytes(body)
    # The author diff runs from the port back to the original: apply reversed.
    # Its first Makefile-only diff targets an unrelated local Makefile; use our
    # explicit SDK build below and retain that diff without applying it.
    patch = port_files['vim3kanji.dif'].replace(b'\r\n', b'\n')
    patch = re.sub(rb'(?m)^--- \.\./vim-3\.0/src/', b'--- src/', patch)
    split = patch.find(b'\ndiff -c', 1)
    if split <= 0:
        raise ValueError('Author source diff layout changed')
    (stage / 'author-makefile.diff').write_bytes(patch[:split])
    normalized = stage / 'author-source.diff'
    normalized.write_bytes(patch[split + 1:])
    shutil.copyfile(source / 'src/makefile.unix', source / 'src/Makefile')
    with (stage / 'logs/patch.log').open('wb') as log:
        subprocess.run(['patch', '--batch', '--binary', '-R', '-p0', '-i',
                        str(normalized.resolve())], cwd=source, stdout=log,
                       stderr=subprocess.STDOUT, check=True)
    for name, body in port_files.items():
        if Path(name).suffix in ('.c', '.h', '.s'):
            (source / 'src' / name).write_bytes(body)
    shutil.copytree(ADAPTER, stage / 'shim')
    shutil.copyfile(ADAPTER / 'compat.c', source / 'src/newlib_compat.c')
    shutil.copyfile(ADAPTER / 'entry.c', source / 'src/fuman_entry.c')
    original = port_files['fc.s'].decode('cp932')
    labels = re.findall(r'^\s*([A-Za-z_][A-Za-z0-9_]*):', original, re.M)
    mapping = {name: 'vim3_fc_' + name.lstrip('_') for name in labels}
    lines = ['/* Copyright 1992 H.Ogasawara(COR.); GNU as syntax adaptation. */', '.data']
    for line in original.splitlines():
        if not line.strip() or line.lstrip().startswith('*') or '.global' in line:
            continue
        if line.strip() == 'set_ask_mode_flag:':
            lines.append('.text')
        for name in sorted(mapping, key=len, reverse=True):
            line = re.sub(r'\b' + re.escape(name) + r'\b', mapping[name], line)
        line = line.replace('.dc.l', '.long').replace('.dc.w', '.word').replace('$', '0x')
        line = re.sub(r'\b([da][0-7]|sp|pc)\b', r'%\1', line)
        line = line.replace('moveq.l', 'moveq').replace('pea.l', 'pea')
        line = re.sub(r'(vim3_fc_(?:ask_mode|led_mode|exec_led_flag))\(%pc\)', r'\1', line)
        lines.append(line)
    for name in ('fep_on', 'fep_off', 'fep_force_off', 'fep_all_off',
                 'fep_force_on', 'fep_init', 'fep_term'):
        lines += ['.globl ' + name, name + ':', ' move.l %d2,-(%sp)',
                  ' bsr vim3_fc_' + name, ' move.l (%sp)+,%d2', ' rts']
    (source / 'src/fc_gas.s').write_text('\n'.join(lines) + '\n')
    modifications = []
    if not legacy:
        main = source / 'src/main.c'
        before = main.read_bytes()
        main.write_bytes(dos_output_option(before))
        modifications.append(dict(file='src/main.c',
            description='Treat Human -d DOS output as a flag instead of consuming the next argument',
            original_sha256=hashlib.sha256(before).hexdigest(), modified_sha256=sha(main)))
    return source, modifications


def configuration(sdk, legacy=False):
    env = os.environ.copy()
    if sdk:
        env['PATH'] = str(sdk.resolve()) + os.pathsep + env.get('PATH', '')
    compiler = shutil.which('m68k-xelf-gcc', path=env.get('PATH'))
    converter = shutil.which('elf2x68k.py', path=env.get('PATH'))
    if not compiler or not converter:
        raise ValueError('Vim build requires m68k-xelf-gcc and elf2x68k.py on PATH')
    config = dict(version='3.0 x68.7', recipe_sha256=sha(Path(__file__)),
                  adapter_hashes=inventory(ADAPTER), upstream_url=UPSTREAM_URL,
                  upstream_sha256=UPSTREAM_SHA256, port_url=PORT_URL,
                  port_sha256=PORT_SHA256, port_source_sha256=PORT_SOURCE_SHA256,
                  compiler=subprocess.check_output([compiler, '--version'], env=env,
                                                   text=True).splitlines()[0],
                  converter_sha256=sha(Path(converter)), entry_wrapper=not legacy,
                  runtime_notices={name:sha(ROOT/'LICENSES'/original)
                                   for name, original in RUNTIME_NOTICES.items()})
    return config, compiler, converter, env


def build(sdk=None, legacy=False):
    config, compiler, converter, env = configuration(sdk, legacy)
    archives = fetch()
    if (OUT / 'target').exists():
        raise ValueError('Vim target exists; use ensure for incremental rebuilding')
    with tempfile.TemporaryDirectory(dir=OUT) as work:
        stage = Path(work)
        (stage / 'logs').mkdir()
        (stage / 'objects').mkdir()
        source, modifications = prepare(stage, *archives, legacy=legacy)
        flags = ['-m68000', '-Os', '-ffunction-sections', '-fdata-sections',
                 '-DHUMAN', '-DUNIX', '-Dlinux', '-DKANJI', '-DSJIS',
                 '-DNO_FREE_NULL', '-DVIM_ISSPACE', '-DWEBB_COMPLETE',
                 '-DWEBB_KEYWORD_COMPL', '-DSOME_BUILTIN_TCAPS',
                 '-finput-charset=CP932', '-I../../shim',
                 '-D__DATE__="Dec  5 2026"', '-D__TIME__="07:11:22"']
        commands = []
        def run(command, cwd, log):
            commands.append([Path(command[0]).name, *command[1:]])
            with (stage / 'logs' / log).open('wb') as output:
                result = subprocess.run(command, cwd=cwd, env=env, stdout=output,
                                        stderr=subprocess.STDOUT)
            if result.returncode:
                failed = OUT / ('failed-build-' + str(time.time_ns()))
                stage.rename(failed)
                raise ValueError('Vim build failed; see ' + str(failed/'logs'/log))
        for name in UNITS + ([] if legacy else ['fuman_entry']):
            extra = []
            if name == 'digraph':
                extra += ['-finput-charset=ISO-8859-1', '-fexec-charset=ISO-8859-1']
            if name == 'main' and not legacy:
                extra += ['-Dmain=fuman_vim_main']
            extension = '.s' if name == 'fc_gas' else '.c'
            run([compiler, *flags, *extra, '-c', name + extension,
                 '-o', '../../objects/' + name + '.o'], source / 'src', name + '.log')
        objects = ['objects/' + p.name for p in sorted((stage / 'objects').glob('*.o'))]
        run([compiler, '-m68000', '-Wl,--gc-sections,-Map,VIMOS.map', '-o',
             'VIMOS.X', *objects], stage, 'link.log')
        run([converter, '-s', '-o', 'VIM.X', 'VIMOS.X.elf'], stage, 'strip.log')
        binary = (stage / 'VIM.X').read_bytes()
        if binary[:2] != b'HU' or int.from_bytes(binary[28:32], 'big') != 0:
            raise ValueError('Expected a stripped Human68k X-format editor')
        report = dict(config, compile_flags=flags, commands=commands,
                      source_modifications=modifications,
                      source_hashes=inventory(source), shim_hashes=inventory(stage / 'shim'),
                      vim_bytes=len(binary), vim_sha256=sha(stage / 'VIM.X'),
                      notes=['Original source and porter diff, compiled with identified SDK/Newlib.',
                             'No original old-library executable is used.',
                             'Build timestamp fixed for reproducibility.'])
        (stage / 'BUILD.json').write_text(json.dumps(report, indent=2) + '\n')
        with (stage / 'source.tar.gz').open('wb') as raw, \
                gzip.GzipFile(filename='', fileobj=raw, mode='wb', mtime=0) as compressed, \
                tarfile.open(fileobj=compressed, mode='w') as archive:
            paths = [p for sub in ('source', 'shim', 'author')
                     for p in sorted((stage / sub).rglob('*')) if p.is_file()]
            paths += [stage / 'BUILD.json', stage / 'author-source.diff',
                      stage / 'author-makefile.diff', Path(__file__), ROOT / 'LICENSE',
                      ADAPTER / 'rebuild.py']
            for p in paths:
                body = p.read_bytes()
                name = ('build-vim.py' if p == Path(__file__) else
                        'FUMAN-LICENSE' if p == ROOT / 'LICENSE' else
                        'REBUILD.py' if p == ADAPTER / 'rebuild.py' else str(p.relative_to(stage)))
                member = tarfile.TarInfo(name)
                member.size, member.mtime = len(body), 0
                archive.addfile(member, io.BytesIO(body))
        files = inventory(stage, ('TARGET.json',))
        (stage / 'TARGET.json').write_text(json.dumps(dict(configuration=config, files=files), indent=2) + '\n')
        stage.rename(OUT / 'target')
    print('Built Vim 3.0 x68.7:', len(binary), 'bytes')


def package():
    target = OUT / 'target'
    if not valid_inventory(target, read_json(target / 'TARGET.json').get('files', {})):
        raise ValueError('Vim build inputs or target changed; run ensure')
    with tempfile.TemporaryDirectory(dir=OUT) as work:
        stage = Path(work)
        (stage / 'BIN').mkdir()
        (stage / 'LICENSES').mkdir()
        shutil.copyfile(target / 'VIM.X', stage / 'BIN/VIM.X')
        shutil.copyfile(target / 'author/vim.hlp', stage / 'BIN/VIM.HLP')
        for name in ('VIM.RC', 'FXVIM.RC'):
            shutil.copyfile(ADAPTER / name, stage / 'BIN' / name)
        for name, original in RAW_NOTICES.items():
            shutil.copyfile(target / 'author' / original, stage / 'LICENSES' / name)
        for name, original in RUNTIME_NOTICES.items():
            shutil.copyfile(ROOT / 'LICENSES' / original, stage / 'LICENSES' / name)
        manifest = dict(editor=read_json(target / 'BUILD.json'), files=inventory(stage),
                        original_license='Vim 3.0 uganda.txt public-domain statement and porter notices; SDK terms separate',
                        source_bundle='build/optional/vim/source.tar.gz',
                        original_executable_included=False)
        (stage / 'MANIFEST.TXT').write_text(json.dumps(manifest, indent=2) + '\n')
        preserve(OUT / 'package')
        stage.rename(OUT / 'package')
    shutil.copyfile(target / 'source.tar.gz', OUT / 'source.tar.gz')
    shutil.copyfile(target / 'BUILD.json', OUT / 'BUILD.json')
    print('Ready Vim package:', OUT / 'package')


def ensure(sdk=None, upstream=None, port=None, legacy=False):
    fetch(upstream, port)
    config = configuration(sdk, legacy)[0]
    target = OUT / 'target'
    marker = read_json(target / 'TARGET.json')
    if marker.get('configuration') != config or not valid_inventory(target, marker.get('files', {})):
        preserve(target)
        build(sdk, legacy)
    bundle = OUT / 'package'
    packaged = read_json(bundle / 'MANIFEST.TXT')
    if (packaged.get('editor') != read_json(target / 'BUILD.json') or
            inventory(bundle, ('MANIFEST.TXT',)) != packaged.get('files')):
        package()
    print('Ready Vim 3.0 x68.7 package:', bundle)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['fetch', 'build', 'package', 'ensure'])
    parser.add_argument('--sdk-bin', type=Path)
    parser.add_argument('--upstream-archive', '--archive', dest='upstream_archive', type=Path)
    parser.add_argument('--port-archive', type=Path)
    parser.add_argument('--legacy-entry', action='store_true',
                        help='Build original main without Fuman startup defaults (comparison only)')
    parser.add_argument('--output', type=Path,
                        help='Override the generated build/optional/vim directory')
    args = parser.parse_args()
    global OUT
    if args.output:
        OUT = args.output.resolve()
    try:
        if args.action == 'fetch':
            fetch(args.upstream_archive, args.port_archive)
        elif args.action == 'build':
            fetch(args.upstream_archive, args.port_archive)
            build(args.sdk_bin, args.legacy_entry)
        elif args.action == 'package':
            package()
        else:
            ensure(args.sdk_bin, args.upstream_archive, args.port_archive, args.legacy_entry)
    except (ValueError, OSError, subprocess.CalledProcessError, tarfile.TarError) as exc:
        parser.exit(1, str(exc) + '\n')


if __name__ == '__main__':
    main()
