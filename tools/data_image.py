"""Original writable, non-bootable FAT12 companion image (MIT)."""
from pathlib import Path
import struct
import mkxdf128 as xdf
from fatjournal import NAME, record


def render(tree: Path) -> tuple[bytes, dict]:
    """Keep the boot image's geometry, but reserve no kernel or application."""
    disk = bytearray(xdf.DISK_SIZE)
    # No BRA/bootstrap or FB01 entry marker: this is a data disk, not an OS.
    disk[2:10] = b'FUMANDAT'
    struct.pack_into('<H', disk, 11, xdf.SECTOR)
    disk[13] = 1
    struct.pack_into('<H', disk, 14, xdf.RESERVED)
    disk[16] = xdf.FATS
    struct.pack_into('<HHBHHH', disk, 17, xdf.ROOT_ENTRIES,
                     xdf.DISK_SIZE // xdf.SECTOR, 0xfe, xdf.FAT_SECTORS, 8, 2)
    fat = bytearray(xdf.FAT_SECTORS * xdf.SECTOR)
    fat[:3] = b'\xfe\xff\xff'
    xdf.fat_set(fat, 2, 0xfff)
    root = (xdf.RESERVED + xdf.FATS * xdf.FAT_SECTORS) * xdf.SECTOR
    disk[root:root + 11] = NAME
    disk[root + 11] = 7
    struct.pack_into('<HHI', disk, root + 24,
                     ((2026 - 1980) << 9) | (1 << 5) | 1, 2, xdf.SECTOR)
    disk[xdf.DATA_LBA * xdf.SECTOR:(xdf.DATA_LBA + 1) * xdf.SECTOR] = record()
    for index in range(xdf.FATS):
        start = (xdf.RESERVED + index * xdf.FAT_SECTORS) * xdf.SECTOR
        disk[start:start + len(fat)] = fat
    return xdf.add_noticed_tree(bytes(disk), tree, data_disk=True)
