# SASI/SCSI read-only transport checks

[日本語](storage.ja.md)

The experimental storage modules provide bounded block reads and a `STORCHK.X`
diagnostic. They are **not yet resident CONFIG.SYS block drivers** and do not
mount partitions or add DOS drive letters. Existing HDD filesystem restrictions
still apply. Use disposable test images only.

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

The SASI path has been exercised on ix68k with 256-byte test sectors. Direct
SCSI remains unverified on a working controller: the tested ix68k build omits
the BSY signal during connected phases, so this diagnostic rejects the transfer
as disconnected. Do not remove the bus-state checks to bypass that failure.
