"""Incremental Make image target with preservation of guest-written data (MIT)."""
from pathlib import Path
import argparse
import contextlib
import hashlib
import io
import json
import os
import tempfile
import shutil
import mkxdf128


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def merge_image_trees(trees, destination, with_fep):
    """Merge explicitly supplied trees without overwriting different contents."""
    from fattree import _name
    destination.mkdir()

    def merge(source, target):
        seen=set()
        for entry in sorted(source.iterdir()):
            key=_name(entry.name)
            if key in seen:
                raise ValueError('case-insensitive duplicate tree member: '+str(entry))
            seen.add(key)
            if entry.is_symlink() or not (entry.is_file() or entry.is_dir()):
                raise ValueError('symlink or nonregular tree member: '+str(entry))
            matches=[p for p in target.iterdir() if p.name.upper()==entry.name.upper()]
            out=matches[0] if matches else target/entry.name
            if entry.is_dir():
                if out.exists() and not out.is_dir():
                    raise ValueError('conflicting image tree path: '+str(entry))
                out.mkdir(exist_ok=True)
                merge(entry,out)
            elif out.exists():
                if not out.is_file() or out.read_bytes()!=entry.read_bytes():
                    raise ValueError('conflicting image tree file: '+str(entry))
            else:
                shutil.copyfile(entry,out)

    for source in trees:
        merge(source,destination)
    if with_fep:
        bins=[p for p in destination.iterdir() if p.name.upper()=='BIN' and p.is_dir()]
        if not bins or not any(p.name.upper()=='CANNA.X' and p.is_file() for p in bins[0].iterdir()):
            raise ValueError('WITH_FEP requires BIN/CANNA.X in the input trees')
        for name in ('CONFIG.SYS','AUTOEXEC.SH'):
            if any(p.name.upper()==name for p in destination.iterdir()):
                raise ValueError('WITH_FEP startup conflicts with '+name+
                                 '; use WITH_FEP=0 and configure your own startup files')
        (destination/'CONFIG.SYS').write_bytes(b'PROCESS=8 2 1\r\n')
        (destination/'AUTOEXEC.SH').write_bytes(b'path A:\\BIN\r\nA:\\BIN\\CANNA.X --install\r\n')
    return destination


def update(boot, loader, program, output, user_entry=False, tree=None, replace_modified=False, with_fep=False):
    if with_fep and program.name.upper()!='SHELL.X':
        raise ValueError('WITH_FEP requires SHELL.X as the startup program')
    trees=[] if tree is None else ([tree] if isinstance(tree,Path) else list(tree))
    state_path = output.with_name(output.name + '.inputs.json')
    if output.is_symlink() or state_path.is_symlink():
        raise ValueError('output and build record must not be symlinks')
    protected = (boot, loader, program, Path(__file__), Path(mkxdf128.__file__),
                 Path(__file__).with_name('fattree.py'), Path(__file__).with_name('fatjournal.py'),
                 *mkxdf128.notice_sources().values())
    input_paths = {p.resolve() for p in protected}
    if output.resolve() in input_paths or state_path.resolve() in input_paths:
        raise ValueError('output or build record must not overwrite an input')
    for source in trees:
        if source.is_symlink() or not source.is_dir():
            raise ValueError('tree root must be a real directory: '+str(source))
        if (output.resolve().is_relative_to(source.resolve()) or
                state_path.resolve().is_relative_to(source.resolve())):
            raise ValueError('output and build record must not be inside the input tree')
    inputs = [boot, loader, program, Path(__file__), Path(mkxdf128.__file__),
              Path(__file__).with_name('fattree.py'), Path(__file__).with_name('fatjournal.py')]
    inputs += list(mkxdf128.notice_sources().values())
    for source in trees:
        # Include directory names and reject symlinks before hashing any member.
        inputs += [source,*sorted(source.rglob('*'))]
    records = []
    for path in inputs:
        if path.is_symlink():
            raise ValueError('symlink input: ' + str(path))
        records.append([str(path.resolve()), digest(path) if path.is_file() else 'directory'])
    fingerprint = hashlib.sha256(json.dumps([records, user_entry, with_fep], sort_keys=True).encode()).hexdigest()
    try:
        previous = json.loads(state_path.read_text())
    except (OSError, ValueError):
        previous = {}
    if output.exists() and previous.get('inputs') == fingerprint and not replace_modified:
        print(f'{output}: inputs unchanged; existing guest image preserved')
        return
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.fuman-image-', dir=output.parent) as temporary:
        candidate = Path(temporary) / output.name
        merged=merge_image_trees(trees,Path(temporary)/'tree',with_fep) if trees or with_fep else None
        log = io.StringIO()
        with contextlib.redirect_stdout(log):
            mkxdf128.build(boot, loader, program, candidate, user_entry=user_entry, tree=merged)
        candidate_hash = digest(candidate)
        if output.exists() and digest(output) not in (previous.get('generated'), candidate_hash) and not replace_modified:
            raise ValueError(f'{output}: existing image has guest edits or no build record; preserved. '
                             'Use a different OUTPUT, or REPLACE_MODIFIED_IMAGE=1 to replace it explicitly.')
        if not output.exists() or digest(output) != candidate_hash:
            os.replace(candidate, output)
        state_path.write_text(json.dumps({'inputs': fingerprint, 'generated': candidate_hash}, indent=2) + '\n')
        print(log.getvalue().replace(str(candidate), str(output)), end='')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('boot', 'loader', 'program', 'output'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--user-entry', action='store_true')
    parser.add_argument('--tree', type=Path, action='append')
    parser.add_argument('--with-fep', action='store_true')
    parser.add_argument('--replace-modified', action='store_true')
    args = parser.parse_args()
    try:
        update(**vars(args))
    except (OSError, ValueError) as error:
        parser.exit(1, f'image build: {error}\n')


if __name__ == '__main__':
    main()
