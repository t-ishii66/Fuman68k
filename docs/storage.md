# SASI/SCSI storage and native HDD boot

[日本語](storage.ja.md)

The experimental storage modules provide bounded block reads and a `STORCHK.X`
diagnostic. An experimental `SCSIDRV.X` can also register a read-only,
explicitly selected FAT12 slice through CONFIG.SYS. General HDD partition
recognition and large FAT16 volumes are not supported by this driver. The SASI
path is still a diagnostic transport only. Use disposable test images only.

## Native SCSI HDD boot (experimental)

This profile boots Fuman and SHELL directly from a generated HDD, without an
OS floppy, Human68k boot sector or COMMAND.X. Firmware is not included: supply
compatible external SCSI firmware and select **SCSI target ID 0** as its boot
device. The diagnostic PIO transports described below are separate from this
firmware-assisted boot path.

The first supported layout is a **16 MiB HDS containing one 1,261,568-byte FAT12
boot volume at offset 32 KiB**. The rest is unused, not additional filesystem
capacity. General Human68k FAT16 HDDs, arbitrary partitions, other targets,
other sector sizes and native SASI boot are unsupported.

After the [Ubuntu build setup](BUILD.md), run:

```sh
make hdd-image HDD_OUTPUT=build/fuman68k.hds
```

The image includes the minimum external commands, rebuilt Vim and notices, and
the original `SYS/FDD1.X` adapter. Canna is absent by default. The intermediate
`build/hdd-volume.xdf` contains an HDD-only kernel: **do not boot it as a floppy**.
It rejects that handoff before initializing filesystems. Use the `.hds` output.

Existing output files and symlinks are refused. To rebuild, choose a new
`HDD_OUTPUT` or retain/move the previous image yourself. The tool does not format
an existing HDD. Normal `make` continues to create the standard XDF; switching
profiles rebuilds kernel objects to prevent incompatible cached objects.

Attach the HDS as a 512-byte-sector SCSI disk at ID 0, enable the external SCSI
interface, and select HDD boot in the emulator/firmware settings. No floppy is
needed to reach SHELL. The tested setup is MAME x68000, IPL 1.0, cz6bs1 external
SCSI, with 4 MiB and 12 MiB RAM. Other emulator/firmware combinations are unverified.

| Drive | Native HDD boot |
| --- | --- |
| A: | Generated HDD boot volume |
| B: | Physical floppy 0 |
| C: | Physical floppy 1 through the bundled DEVICE adapter |

The generator prepends `DEVICE=\SYS\FDD1.X` to CONFIG.SYS; retain it as the first
DEVICE line. Physical IOCS floppy numbers are unchanged. B/C admit supported
2HD XDF media, including first insertion after HDD boot. Replacing an already
mounted C: with different media requires a reboot in this initial adapter;
automatic C: remount with live handles is unsupported.

For example, after inserting writable data floppies:

```text
pwd
ls -lF A:/BIN
COPY A:/LICENSES/FUMAN.TXT B:/NOTICE.TXT
COPY B:/NOTICE.TXT C:/NOTICE.TXT
```

To add CONFIG.SYS settings, AUTOEXEC.SH or programs using a fresh
[extra-file tree](XDF-GUIDE.md):

```sh
make hdd-image TREE=build/my-root HDD_OUTPUT=build/custom.hds
```

`SYS/FDD1.X` is reserved. Use uppercase SYS and CONFIG.SYS names in the tree.
This native profile replaces the older fixed-C: FAT16 Linux-data bridge; that
bridge remains in the floppy-boot profile. CUI commands and scripts are tested;
FX-WINDOW task file sessions and resident FEP integration are unsupported in
this first native boot profile.

The IPL, transport, generator and FDD1 adapter are original MIT code. Included
Vim and SDK runtimes retain their own notices in LICENSES; see
[third-party terms](../THIRD_PARTY.md). Firmware remains a separate dependency
and is never packaged in the HDS.

## Build and prepare a test disk

After the [Ubuntu SDK setup](BUILD.md), run from the repository root:

```sh
make -C userland/storage-check
mkdir -p build/storage-check/tree/BIN
cp build/storage-check/STORCHK.X build/storage-check/tree/BIN/
make TREE=build/storage-check/tree OUTPUT=build/storage-check/console.xdf
```

Create new deterministic media; existing files are never overwritten:

```sh
python3 tools/mkstorage_fixture.py build/storage-check/sasi.hds --sector-bytes 256 --sectors 16384 --x68scsi-header
python3 tools/mkstorage_fixture.py build/storage-check/scsi.hds --sector-bytes 512 --sectors 8192 --x68scsi-header
```

These images contain identification and test data, not a filesystem or bootable
HDD. Boot `console.xdf` from floppy drive 0. In ix68k, connect the SASI fixture
as unit 0 and the SCSI fixture as unit 2; its two controllers share attached units.
Then run these separately:

```text
STORCHK sasi 0 256 16384
STORCHK scsi 2
```

The diagnostic compares the first, adjacent, middle and final sectors with the
known fixture bytes. A mismatch or transfer error returns failure. No format,
write command, bus reset or automatic retry is issued. Retain the original
images and compare their hashes after testing.

## CONFIG.SYS SCSI driver

Build the optional driver after the Ubuntu SDK setup:

```sh
make -C userland/storage-driver
mkdir -p build/storage-driver/tree/SYS build/storage-driver/files
cp build/storage-driver/SCSIDRV.X build/storage-driver/tree/SYS/
printf 'DEVICE=\\SYS\\SCSIDRV.X 2 64 1232\r\n' > build/storage-driver/tree/CONFIG.SYS
printf 'Hello from the SCSI volume\r\n' > build/storage-driver/files/HELLO.TXT
```

Create a new 4 MiB test HDD containing a 1232-sector FAT12 slice, rather than
using the raw pattern fixtures above. Run this from the repository root:

```sh
python3 - <<'PYCODE'
from pathlib import Path
import sys
sys.path.insert(0, 'tools')
from data_image import render
volume, _ = render(Path('build/storage-driver/files'))
hdd = bytearray(8192 * 512)
hdd[:8] = b'X68SCSI1'
hdd[8:10] = (512).to_bytes(2, 'big')
hdd[10:14] = (8192).to_bytes(4, 'big')
hdd[64 * 512:64 * 512 + len(volume)] = volume
with Path('build/storage-driver/test.hds').open('xb') as out:
    out.write(hdd)
PYCODE
make WITH_CANNA=0 TREE=build/storage-driver/tree OUTPUT=build/storage-driver/console.xdf
```

Attach `test.hds` as SCSI ID 2 on the corrected ix68k build described below,
and boot `console.xdf` from FD0. The first successfully registered external unit
is E:; use `ls E:/` and `cat E:/HELLO.TXT` from the shell. Additional external
units consume subsequent letters. The CONFIG.SYS arguments are decimal target
ID (0–6), starting physical **512-byte** sector, and number of logical
**1024-byte** sectors. The example selects offset 32768 bytes and 1232 logical
sectors. It does not scan a partition table or change the HDD boot path.

The driver accepts only 512-byte SCSI media and the current external-volume
profile: FAT12, 1024 bytes/sector, one sector/cluster, at most 1232 sectors,
one or two FATs, at most two sectors/FAT and 192 root entries. Other layouts
fail INIT instead of creating a usable drive. This is not general Human68k
HDD compatibility. Only fixed, nonremovable media are supported; restart the
emulator after replacing a fixed HDD. Write requests are rejected by the
driver. Buffered DOS writes can report success before CLOSE/flush reports an
I/O error; do not use this volume for editing, compiling or saving files.
The default disk build does not automatically install this optional driver.

## Transfer paths and limits

| Mode | Interface | Current limits |
| --- | --- | --- |
| `sasi` | Direct SASI DATA/STATUS PIO | READ(6), LUN 0, explicit geometry, 21-bit block addresses |
| `scsi` | Direct internal MB89352 TEMP handshake | READ CAPACITY(10), READ(10), initiator ID 7, LUN 0 |
| `scsi-iocs` | Firmware IOCS F5 | Recognized ROM vector slots only; READ(6), LUN 0, first 21-bit block range |

Use `scsi` only where the internal controller exists at `0xE96020`. Automatic
hardware detection and bus-error recovery are not provided. The initial direct
SCSI path does not support disconnect/reselection or linked commands. A failed
command may leave its target busy; recovery is an explicit caller policy.
Polling limits bound work, not calibrated elapsed time. The IOCS path depends
on firmware for transfer timeouts and safely refuses the default unsupported
IOCS handler. Resident RAM replacements are not recognized by its initial guard.

The common layer validates the complete range and buffer size before I/O,
splits transfers, and reports completed whole sectors on partial failure.
A nonzero status remains an error even when all data bytes were received.
Transport sector sizes of 256, 512 and 1024 bytes are accepted; this does not
certify every size on every controller or emulator.

All new transport, fixture and diagnostic code is original MIT-licensed code.
It includes no Human68k driver, firmware or extracted ROM data. Protocol
references include *Inside X68000* (SASI, printed pages 438–439) and the Fujitsu
[MB87030 manual](https://ftpmirror.your.org/pub/misc/bitsavers/components/fujitsu/scsi/MB87030scsiUserMan_May86.pdf)
(manual initiator transfer and TEMP register, printed pages 29 and 35).

The SASI path has been checked with 256-byte sectors, and the direct SCSI path
with 512-byte sectors, using disposable 4 MiB images on a locally corrected
ix68k build. The SCSI path requires BSY throughout connected phases and ACK
release on Reset ACK/REQ. ix68k commit `6c58924` needs emulator corrections for
those signals; unmodified builds are not a supported direct-SCSI test target.
Physical hardware, MAME and MPX68K remain unverified for these new transports.
