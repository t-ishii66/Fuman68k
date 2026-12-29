#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Original deterministic raw test media; not a filesystem/bootable HDD."""
import argparse
from pathlib import Path


def sector(lba: int, size: int) -> bytes:
    data = bytearray((lba * 17 + i * 13 + 0x5A) & 255 for i in range(size))
    data[:8] = b"FUMANRD1"
    data[8:12] = lba.to_bytes(4, "big")
    data[12:14] = size.to_bytes(2, "big")
    return bytes(data)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--sector-bytes", type=int, choices=(256, 512, 1024), required=True)
    parser.add_argument("--sectors", type=int, required=True)
    parser.add_argument("--x68scsi-header", action="store_true", help="use an X68SCSI1 identification sector for emulator attachment")
    args = parser.parse_args()
    if not 4 <= args.sectors <= 0x200000:
        parser.error("sectors must be 4..2097152")
    # Exclusive creation prevents overwriting an existing disk or test result.
    with args.output.open("xb") as out:
        for lba in range(args.sectors):
            data = sector(lba, args.sector_bytes)
            if lba == 0 and args.x68scsi_header:
                data = b"X68SCSI1" + args.sector_bytes.to_bytes(2, "big") + args.sectors.to_bytes(4, "big") + data[14:]
            out.write(data)


if __name__ == "__main__":
    main()
