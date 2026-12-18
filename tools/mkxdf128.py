"""Package two original Fuman68k boot stages into an X68000 2HD XDF."""
from pathlib import Path
import struct
import argparse
import shutil
import tempfile
from fatjournal import NAME as JOURNAL_NAME, record as journal_record

SECTOR = 1024
DISK_SIZE = 77 * 2 * 8 * SECTOR
RESERVED = 1
KERNEL_SECTORS = 136
KERNEL_NAME = b"FUMAN   SYS"
FATS = 2
FAT_SECTORS = 2
ROOT_ENTRIES = 192
ROOT_SECTORS = ROOT_ENTRIES * 32 // SECTOR
DATA_LBA = RESERVED + FATS * FAT_SECTORS + ROOT_SECTORS
KERNEL_LBA = DATA_LBA


def notice_sources() -> dict[str, Path]:
    """Notices for the kernel and SDK runtime; application notices remain extra."""
    root = Path(__file__).resolve().parents[1]
    return {
        'FUMAN.TXT': root / 'LICENSE',
        'SDK-BSD.TXT': root / 'LICENSES/elf2x68k-src-LICENSE.txt',
        'NEWLIB.TXT': root / 'LICENSES/COPYING.NEWLIB-4.5.0.20241231.txt',
        'GCC-GPL.TXT': root / 'LICENSES/GCC-13.4.0-COPYING3.txt',
        'GCC-RT.TXT': root / 'LICENSES/GCC-13.4.0-COPYING.RUNTIME.txt',
    }


def add_noticed_tree(image: bytes, tree: Path | None, *, data_disk: bool = False):
    from fattree import add_tree
    with tempfile.TemporaryDirectory(prefix='fuman-notices-') as temporary:
        merged = Path(temporary) / 'tree'
        if tree is None:
            merged.mkdir()
        else:
            # Preserve symlinks for fattree's explicit rejection, never follow them.
            if tree.is_symlink():
                raise ValueError('tree root must not be a symlink')
            shutil.copytree(tree, merged, symlinks=True)
        matches = [p for p in merged.iterdir() if p.name.upper() == 'LICENSES']
        if len(matches) > 1:
            raise ValueError('case-insensitive duplicate LICENSES directory')
        notices = matches[0] if matches else merged / 'LICENSES'
        if notices.is_symlink():
            raise ValueError('LICENSES must not be a symlink')
        notices.mkdir(exist_ok=True)
        for name, source in notice_sources().items():
            same = [p for p in notices.iterdir() if p.name.upper() == name]
            if same:
                if len(same) != 1 or same[0].is_symlink() or not same[0].is_file() or same[0].read_bytes() != source.read_bytes():
                    raise ValueError('conflicting required license notice: ' + name)
            else:
                shutil.copyfile(source, notices / name)
        return add_tree(image, merged, data_disk=data_disk)


def fat_set(fat: bytearray, cluster: int, value: int) -> None:
    off = cluster + cluster // 2
    pair = int.from_bytes(fat[off:off + 2], "little")
    if cluster & 1:
        pair = (pair & 0x000F) | (value << 4)
    else:
        pair = (pair & 0xF000) | value
    fat[off:off + 2] = pair.to_bytes(2, "little")


def boot_name83(name: str) -> bytes:
    parts = name.upper().split(".")
    if (not name.isascii() or len(parts) != 2 or not 1 <= len(parts[0]) <= 8 or parts[1] != "X"
            or any(c not in "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-" for c in parts[0])):
        raise ValueError("boot name must be 8.3 .X using letters, digits, _ or -")
    return parts[0].ljust(8).encode("ascii") + b"X  "


def data_name83(name: str) -> bytes:
    parts = name.upper().split(".")
    if (not name.isascii() or not 1 <= len(parts) <= 2 or not 1 <= len(parts[0]) <= 8
            or (len(parts) == 2 and not 1 <= len(parts[1]) <= 3)
            or any(c not in "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-" for part in parts for c in part)):
        raise ValueError("data filename must be ASCII 8.3 using letters, digits, _ or -")
    return (parts[0].ljust(8) + (parts[1] if len(parts) == 2 else "").ljust(3)).encode("ascii")


def build(boot_path: Path, loader_path: Path, program_path: Path, out_path: Path,
          fragmented: bool = False, boot_name: str | None = None, extra_files: tuple[Path, ...] = (), user_entry: bool = False, tree: Path | None = None) -> None:
    if out_path.resolve() in {p.resolve() for p in (boot_path, loader_path, program_path, *extra_files, *notice_sources().values())}:
        raise ValueError("output must not overwrite an input")
    if tree is not None and out_path.resolve().is_relative_to(tree.resolve()):
        raise ValueError("output must not be inside the input tree")
    if type(user_entry) is not bool:
        raise ValueError("user_entry must be boolean")
    boot = boot_path.read_bytes()
    loader = loader_path.read_bytes()
    program = program_path.read_bytes()
    if not boot or boot[0] != 0x60 or len(boot) > SECTOR:
        raise ValueError("stage 1 must start with BRA and fit one sector")
    if not loader or len(loader) > KERNEL_SECTORS * SECTOR:
        raise ValueError(f"stage 2 must fit the {KERNEL_SECTORS} sector FUMAN.SYS slot")
    if len(program) < 64 or program[:2] != b"HU":
        raise ValueError("program must be a Human68k .X file")
    if len(program) > 1024 * 1024:
        raise ValueError("program exceeds initial loader limit")
    text, data, _, reloc, symbols = struct.unpack_from(">5I", program, 12)
    if 64 + text + data + reloc + symbols != len(program):
        raise ValueError("inconsistent .X section lengths")
    name83 = boot_name83(program_path.name)
    selected83 = boot_name83(boot_name) if boot_name is not None else name83
    files = [(name83, program)] + [(data_name83(p.name), p.read_bytes()) for p in extra_files]
    if len(files) + 2 > ROOT_ENTRIES or len({KERNEL_NAME, JOURNAL_NAME, *(name for name, _ in files)}) != len(files) + 2:
        raise ValueError("duplicate filename or too many root entries")
    clusters = KERNEL_SECTORS + 1 + sum((len(data) + SECTOR - 1) // SECTOR for _, data in files)
    if DATA_LBA + clusters > DISK_SIZE // SECTOR:
        raise ValueError(f"files need {clusters * SECTOR} bytes; available {(DISK_SIZE // SECTOR - DATA_LBA) * SECTOR} bytes")
    disk = bytearray(DISK_SIZE)
    disk[:len(boot)] = boot
    available = DISK_SIZE // SECTOR - DATA_LBA
    first_user = 3 + KERNEL_SECTORS
    order = (list(range(first_user, available + 2, 2)) + list(range(first_user + 1, available + 2, 2))
             if fragmented else list(range(first_user, available + 2)))
    # Original boot sector plus an independently constructed FAT12 filesystem.
    disk[2:64] = bytes(62)
    disk[2:10] = b"FUMAN68K"
    disk[11:13] = (SECTOR).to_bytes(2, "little")
    disk[13] = 1
    disk[14:16] = RESERVED.to_bytes(2, "little")
    disk[16] = FATS
    disk[17:19] = ROOT_ENTRIES.to_bytes(2, "little")
    disk[19:21] = (DISK_SIZE // SECTOR).to_bytes(2, "little")
    disk[21] = 0xFE
    disk[22:24] = FAT_SECTORS.to_bytes(2, "little")
    disk[24:26] = (8).to_bytes(2, "little")
    disk[26:28] = (2).to_bytes(2, "little")
    disk[32:36] = b"FB01"
    disk[36:47] = selected83
    disk[48] = int(user_entry)
    fat = bytearray(FAT_SECTORS * SECTOR)
    fat[:3] = b"\xfe\xff\xff"
    cursor = 0
    root = (RESERVED + FATS * FAT_SECTORS) * SECTOR
    system = loader + bytes(KERNEL_SECTORS * SECTOR - len(loader))
    all_files = [(KERNEL_NAME, system, 7, list(range(2, 2 + KERNEL_SECTORS))),
                 (JOURNAL_NAME, journal_record(), 7, [2 + KERNEL_SECTORS])] + [(name, data, 0x20, None) for name, data in files]
    for index, (file_name, data_bytes, attribute, fixed_chain) in enumerate(all_files):
        n = (len(data_bytes) + SECTOR - 1) // SECTOR
        chain = fixed_chain if fixed_chain is not None else order[cursor:cursor + n]
        if fixed_chain is None: cursor += n
        for i, cluster in enumerate(chain):
            chunk = data_bytes[i * SECTOR:(i + 1) * SECTOR]
            offset = (DATA_LBA + cluster - 2) * SECTOR
            disk[offset:offset + len(chunk)] = chunk
            fat_set(fat, cluster, chain[i + 1] if i + 1 < n else 0xFFF)
        entry = root + index * 32
        disk[entry:entry + 11] = file_name
        disk[entry + 11] = attribute
        # Deterministic FAT timestamp for original build fixtures: 2026-01-01, 00:00.
        disk[entry + 24:entry + 26] = (((2026 - 1980) << 9) | (1 << 5) | 1).to_bytes(2, "little")
        disk[entry + 26:entry + 28] = (chain[0] if chain else 0).to_bytes(2, "little")
        disk[entry + 28:entry + 32] = len(data_bytes).to_bytes(4, "little")
    for copy in range(FATS):
        offset = (RESERVED + copy * FAT_SECTORS) * SECTOR
        disk[offset:offset + len(fat)] = fat
    disk, stats = add_noticed_tree(bytes(disk), tree)
    print(f"tree: {stats['addedfiles']} files, free={stats['free_bytes']} bytes")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(disk)
    print(f"{out_path}: {len(disk)} bytes, stage1={len(boot)}, stage2={len(loader)}, {program_path.name}={len(program)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("boot", type=Path)
    parser.add_argument("loader", type=Path)
    parser.add_argument("program", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--fragmented", action="store_true")
    parser.add_argument("--boot-name", help="explicit root .X filename (default: input name)")
    parser.add_argument("--file", action="append", type=Path, default=[], help="additional root data file")
    parser.add_argument("--user-entry", action="store_true", help="enter root .X in Human-compatible USER mode")
    parser.add_argument("--tree", type=Path, help="merge an ASCII 8.3 directory tree")
    args = parser.parse_args()
    try:
        build(args.boot, args.loader, args.program, args.output, args.fragmented, args.boot_name, tuple(args.file), args.user_entry, args.tree)
    except (OSError, ValueError) as error:
        parser.exit(1, f"image build: {error}\n")
