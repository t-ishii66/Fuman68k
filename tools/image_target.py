"""Incremental Make image target with preservation of guest-written data (MIT)."""
from pathlib import Path
import argparse
import contextlib
import hashlib
import io
import json
import os
import tempfile
import mkxdf128


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def update(boot, loader, program, output, user_entry=False, tree=None, replace_modified=False):
    state_path = output.with_name(output.name + '.inputs.json')
    if output.is_symlink() or state_path.is_symlink():
        raise ValueError('output and build record must not be symlinks')
    protected = (boot, loader, program, Path(__file__), Path(mkxdf128.__file__),
                 Path(__file__).with_name('fattree.py'), Path(__file__).with_name('fatjournal.py'),
                 *mkxdf128.notice_sources().values())
    input_paths = {p.resolve() for p in protected}
    if output.resolve() in input_paths or state_path.resolve() in input_paths:
        raise ValueError('output or build record must not overwrite an input')
    if tree is not None and (tree.is_symlink() or output.resolve().is_relative_to(tree.resolve())
                             or state_path.resolve().is_relative_to(tree.resolve())):
        raise ValueError('output and build record must not be inside the input tree')
    inputs = [boot, loader, program, Path(__file__), Path(mkxdf128.__file__),
              Path(__file__).with_name('fattree.py'), Path(__file__).with_name('fatjournal.py')]
    inputs += list(mkxdf128.notice_sources().values())
    if tree is not None:
        # Include directory names and reject symlinks before hashing any member.
        inputs += sorted(tree.rglob('*'))
    records = []
    for path in inputs:
        if path.is_symlink():
            raise ValueError('symlink input: ' + str(path))
        records.append([str(path.resolve()), digest(path) if path.is_file() else 'directory'])
    fingerprint = hashlib.sha256(json.dumps([records, user_entry], sort_keys=True).encode()).hexdigest()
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
        log = io.StringIO()
        with contextlib.redirect_stdout(log):
            mkxdf128.build(boot, loader, program, candidate, user_entry=user_entry, tree=tree)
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
    parser.add_argument('--tree', type=Path)
    parser.add_argument('--replace-modified', action='store_true')
    args = parser.parse_args()
    try:
        update(**vars(args))
    except (OSError, ValueError) as error:
        parser.exit(1, f'image build: {error}\n')


if __name__ == '__main__':
    main()
