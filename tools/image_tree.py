"""Combine independent distribution trees without overwriting different files.
Original Fuman68k utility, MIT. Case-insensitive ASCII 8.3 names match FAT.
"""
from pathlib import Path
import tempfile
from fattree import _name, add_tree


def add_trees(image, trees):
    trees=tuple(Path(p) for p in trees)
    if len(trees)==1:return add_tree(image,trees[0])
    with tempfile.TemporaryDirectory(prefix='fuman-image-') as work:
        root=Path(work)
        for folder in trees:
            if folder.is_symlink() or not folder.is_dir():
                raise ValueError('invalid input tree: '+str(folder))
            seen=set()
            for source in sorted(folder.rglob('*')):
                relative=source.relative_to(folder)
                parts=relative.parts
                for part in parts:_name(part)
                key=tuple(part.upper() for part in parts)
                if key in seen:raise ValueError('case-insensitive duplicate: '+str(relative))
                seen.add(key)
                if source.is_symlink() or not (source.is_dir() or source.is_file()):
                    raise ValueError('unsupported input tree member: '+str(relative))
                target=root.joinpath(*key)
                if source.is_dir():
                    if target.exists() and not target.is_dir():
                        raise ValueError('file/directory conflict: '+str(relative))
                    target.mkdir(parents=True,exist_ok=True)
                else:
                    data=source.read_bytes()
                    if target.exists():
                        if not target.is_file() or target.read_bytes()!=data:
                            raise ValueError('different duplicate file: '+str(relative))
                    else:
                        target.parent.mkdir(parents=True,exist_ok=True)
                        target.write_bytes(data)
        return add_tree(image,root)
