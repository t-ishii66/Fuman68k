"""Compose minimum tools and optional Canna companion disks (original, MIT).

Both candidates are validated before either guest image is replaced. Unchanged
inputs preserve guest edits; changed inputs require an unmodified generated
image or the explicit --replace-modified option.
"""
from pathlib import Path
import argparse
import contextlib
import hashlib
import io
import json
import os
import shutil
import tempfile
import data_image
import image_target
import mkxdf128


REQUIRED_BASE_COMMANDS = ('LS', 'CAT', 'CP', 'MV', 'RM', 'MKDIR', 'RMDIR', 'DIR', 'TYPE', 'COPY', 'DEL', 'REN', 'RENAME', 'MD', 'RD', 'ATTRIB', 'CLS', 'VER', 'MOVE', 'FC', 'FIND', 'SORT', 'MORE', 'TREE', 'WHERE', 'DRIVE', 'COPYALL')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def companion_path(output):
    return output.with_name(output.stem + '-ime' + output.suffix)


def read_json(path):
    try:
        return json.loads(path.read_text())
    except (OSError, ValueError):
        return {}


def require_program(package, relative):
    path = package / relative
    if path.is_symlink() or not path.is_file():
        raise ValueError('required minimum command is missing: ' + str(path))
    data = path.read_bytes()
    if len(data) < 64 or data[:2] != b'HU':
        raise ValueError('required command is not a Human68k X executable: ' + str(path))


def require_dictionary(package):
    for name in ('FUZOKUGO.CBD', 'IROHA.CBD', 'IROHA.CLD', 'DICS.DIR'):
        path = package / 'SHARE/IME/CANNA' / name
        if path.is_symlink() or not path.is_file() or not path.stat().st_size:
            raise ValueError('required Canna dictionary is missing or empty: ' + str(path))


def protected_paths(boot, loader, program, output, roots, with_canna):
    outputs = [output]
    if with_canna:
        outputs.append(companion_path(output))
    records = [p.with_name(p.name + '.inputs.json') for p in outputs]
    records.append(output.with_name(output.name + '.set.json'))
    protected = (boot, loader, program, Path(__file__), Path(data_image.__file__),
                 Path(image_target.__file__), Path(mkxdf128.__file__),
                 *mkxdf128.notice_sources().values())
    inputs = {p.resolve() for p in protected}
    stage = output.with_name(output.name + '.userland')
    if stage.is_symlink():
        raise ValueError('userland staging path must not be a symlink')
    for path in outputs + records:
        if path.is_symlink():
            raise ValueError('output and build records must not be symlinks')
        if path.resolve() in inputs:
            raise ValueError('output or build record must not overwrite an input')
        if path.resolve().is_relative_to(stage.resolve()):
            raise ValueError('output must not be inside its userland staging tree')
    for source in roots:
        if source.is_symlink() or not source.is_dir():
            raise ValueError('package/tree root must be a real directory: ' + str(source))
        for path in outputs + records:
            if path.resolve().is_relative_to(source.resolve()):
                raise ValueError('output and build records must not be inside an input tree')
        if (stage.resolve().is_relative_to(source.resolve()) or
                source.resolve().is_relative_to(stage.resolve())):
            raise ValueError('input tree overlaps generated userland staging tree')
    return stage


def subset(package, destination, names):
    destination.mkdir()
    for name in names:
        source = package / name
        if source.exists() or source.is_symlink():
            if source.is_symlink() or not source.is_dir():
                raise ValueError('package subtree must be a real directory: ' + str(source))
            # The merge below rejects symlinks rather than following them.
            shutil.copytree(source, destination / name, symlinks=True)
    return destination


def compose(stage, base, vim, canna, extra_trees, program):
    """Stable trees keep fingerprints deterministic between make invocations."""
    stage.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.userland-trees-', dir=stage.parent) as temporary:
        work = Path(temporary)
        pieces = [subset(base, work / 'base', ('BIN', 'LICENSES')),
                  subset(vim, work / 'vim', ('BIN', 'LICENSES'))]
        if program.name.upper() == 'SHELL.X':
            (work / 'core/BIN').mkdir(parents=True)
            shutil.copyfile(program, work / 'core/BIN/SHELL.X')
            pieces.append(work / 'core')
        if canna:
            pieces.append(subset(canna, work / 'engine', ('BIN', 'LICENSES')))
        image_target.merge_image_trees(pieces + extra_trees, work / 'A', False)
        if canna:
            dictionaries = subset(canna, work / 'dictionary', ('SHARE', 'LICENSES'))
            # Preserve the complete source package's original provenance files.
            for name in ('MANIFEST.TXT', 'README.txt'):
                source = canna / name
                if source.exists():
                    if source.is_symlink() or not source.is_file():
                        raise ValueError('nonregular Canna provenance file: ' + str(source))
                    shutil.copyfile(source, dictionaries / name)
            image_target.merge_image_trees([dictionaries], work / 'B', False)
        if stage.exists():
            shutil.rmtree(stage)
        stage.mkdir()
        (work / 'A').rename(stage / 'A')
        if canna:
            (work / 'B').rename(stage / 'B')


def data_candidate(tree, output):
    inputs = [Path(__file__), Path(data_image.__file__), Path(mkxdf128.__file__),
              Path(mkxdf128.__file__).with_name('fattree.py'),
              Path(mkxdf128.__file__).with_name('fatjournal.py'),
              *mkxdf128.notice_sources().values(), tree, *sorted(tree.rglob('*'))]
    records = []
    for path in inputs:
        if path.is_symlink():
            raise ValueError('symlink input: ' + str(path))
        records.append([str(path.resolve()), sha(path) if path.is_file() else 'directory'])
    disk, stats = data_image.render(tree)
    output.write_bytes(disk)
    state = {'inputs': hashlib.sha256(json.dumps(records, sort_keys=True).encode()).hexdigest(),
             'generated': sha(output)}
    output.with_name(output.name + '.inputs.json').write_text(json.dumps(state, indent=2) + '\n')
    print(f'{output}: dictionary data disk, free={stats["free_bytes"]} bytes')


def plan_install(candidate, output, replace_modified):
    record = output.with_name(output.name + '.inputs.json')
    previous = read_json(record)
    fresh = read_json(candidate.with_name(candidate.name + '.inputs.json'))
    if output.exists() and previous.get('inputs') == fresh['inputs'] and not replace_modified:
        return False
    if (output.exists() and sha(output) not in (previous.get('generated'), fresh['generated'])
            and not replace_modified):
        raise ValueError(f'{output}: existing image has guest edits or no build record; preserved. '
                         'Use a different OUTPUT, or REPLACE_MODIFIED_IMAGE=1 to replace it explicitly.')
    return True


def update(boot, loader, program, output, base_package, vim_package,
           canna_package=None, tree=None, user_entry=False, with_fep=False,
           replace_modified=False):
    if with_fep and not canna_package:
        raise ValueError('WITH_FEP=1 requires Canna')
    roots = [base_package, vim_package] + ([canna_package] if canna_package else []) + (tree or [])
    stage = protected_paths(boot, loader, program, output, roots, bool(canna_package))
    for command in REQUIRED_BASE_COMMANDS:
        require_program(base_package, 'BIN/' + command + '.X')
    require_program(vim_package, 'BIN/VIM.X')
    helpfile = vim_package / 'BIN/VIM.HLP'
    if helpfile.is_symlink() or not helpfile.is_file() or not helpfile.stat().st_size:
        raise ValueError('required Vim help is missing or empty')
    if canna_package:
        require_program(canna_package, 'BIN/CANNA.X')
        require_dictionary(canna_package)
    compose(stage, base_package, vim_package, canna_package, tree or [], program)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.userland-images-', dir=output.parent) as temporary:
        pending = Path(temporary)
        a = pending / output.name
        image_target.update(boot, loader, program, a, user_entry=user_entry,
                            tree=stage / 'A', with_fep=with_fep)
        candidates = [(a, output)]
        if canna_package:
            b = companion_path(a)
            data_candidate(stage / 'B', b)
            candidates.append((b, companion_path(output)))
        # Crucially, a modified B rejects the entire update before replacing A.
        plans = [(candidate, target, plan_install(candidate, target, replace_modified))
                 for candidate, target in candidates]
        for candidate, target, install in plans:
            if not install:
                print(f'{target}: inputs unchanged; existing guest image preserved')
                continue
            state = candidate.with_name(candidate.name + '.inputs.json')
            target_state = target.with_name(target.name + '.inputs.json')
            if not target.exists() or sha(target) != sha(candidate):
                os.replace(candidate, target)
            os.replace(state, target_state)
        record = {'boot': str(output), 'dictionary': str(companion_path(output)) if canna_package else None,
                  'required_commands': ['A:\\BIN\\LS.X', 'A:\\BIN\\CAT.X', 'A:\\BIN\\VIM.X'] + ['A:\\BIN\\' + command + '.X' for command in REQUIRED_BASE_COMMANDS if command not in ('LS', 'CAT')],
                  'dictionary_home': 'B:\\SHARE\\IME' if canna_package else None}
        output.with_name(output.name + '.set.json').write_text(json.dumps(record, indent=2) + '\n')
        print(f'{output}: minimum commands and file-management tools installed')
        if canna_package:
            print(f'Insert {companion_path(output)} in drive B for Canna dictionaries.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('boot', 'loader', 'program', 'output'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--base-package', type=Path, default=Path('build/base-tools/package'))
    parser.add_argument('--vim-package', type=Path, default=Path('build/optional/vim/package'))
    parser.add_argument('--canna-package', type=Path)
    parser.add_argument('--tree', type=Path, action='append')
    parser.add_argument('--user-entry', action='store_true')
    parser.add_argument('--with-fep', action='store_true')
    parser.add_argument('--replace-modified', action='store_true')
    try:
        update(**vars(parser.parse_args()))
    except (OSError, ValueError) as error:
        parser.exit(1, f'userland image build: {error}\n')


if __name__ == '__main__':
    main()
