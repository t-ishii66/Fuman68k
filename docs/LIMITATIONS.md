# Known limitations: 0.01

[日本語](LIMITATIONS.ja.md)

This is a development version targeting MC68000 and Human68k DOS/IOCS
application interfaces. Full Human68k application compatibility is not guaranteed.

- Foreground execution is the default. CONFIG.SYS PROCESS enables bounded
  background-task scheduling; see [task limits](tasks.md). This is not a Unix
  process model or POSIX shell compatibility.
- SHELL 0.7.0 supports the scripting subset described in the [shell reference](shell.md).
  Command history is not available in this version.
- Canna is optional; the default image excludes it. `WITH_CANNA=1` adds
  CANNA.X on A and creates a required B dictionary disk; `WITH_FEP=1` also
  configures automatic resident console input. The FEP is experimental and
  requires PROCESS scheduling and writable dictionaries. Its selected native
  Vim3 port and SHELL have short-text input/saving coverage; Vim Japanese input
  with 2 MiB is not certified. Larger sessions need more free memory. Ctrl+Space
  is the provisional main toggle, with HELP and Ctrl+backslash alternatives.
  Foreground input changes reset preedit/off; removal discards pending input.
  Direct IOCS routing, Human68k KNJCTRL/FEP control and learning are absent.
  FX-WINDOW uses a separate optional local backend, not the console resident
  service. See [Canna](canna.md) for configuration, controls and limits.
- File DOS paths accept `/` and `\` separators. EXEC retains attached DOS
  `/option` syntax: use `A:/BIN/APP`, `BIN/APP.X`, or `BIN\APP` for unambiguous
  program paths. An extensionless relative `BIN/APP` can be interpreted as a
  program plus attached options. Missing explicit paths are not retried as a
  different program.
- General HDD filesystem write/create support is incomplete.
- Native HDD boot supports only the [generated SCSI-ID0 FAT12 profile](storage.md#native-scsi-hdd-boot-experimental); general HDD formats and SASI boot remain unsupported.
- The standard interactive image includes external LS.X, CAT.X and Vim; SHELL
  has no built-in `ls`. Its default command path is `A:\BIN` when unset. LS.X is
  a bounded DOS utility, not all of GNU ls; see [options](shell.md).
- GCC, make, Python and tar/zip/lha packages are not included in the minimum
  image. The full guest compiler kit remains a reference configuration with
  availability/capacity limits; see [development tools](DEVTOOLS.md).
- Firmware/ROM, Human68k and third-party GUI/driver packages require separate
  acquisition under their own terms. The MIT license does not cover them.

Use this development version at your own risk. Bugs may cause crashes, data loss
or disk-image corruption. Back up your data and use disposable copies of disk images.
The software is provided without warranty; see [LICENSE](../LICENSE).
