# Known limitations: 0.01

This is a development version targeting MC68000 and Human68k DOS/IOCS
application interfaces. Full Human68k application compatibility is not guaranteed.

- Foreground execution is the default. CONFIG.SYS PROCESS enables bounded
  background-task scheduling; see [task limits](tasks.md). This is not a Unix
  process model or POSIX shell compatibility.
- SHELL 0.7.0 supports the scripting subset described in the [shell reference](shell.md).
  Command history is not available in this version.
- General HDD filesystem write/create support is incomplete.
- GCC, make, Vim, Python and tar/zip/lha application packages are not bundled.
- Firmware/ROM, Human68k and third-party GUI/driver packages require separate
  acquisition under their own terms. The MIT license does not cover them.

Use this development version at your own risk. Bugs may cause crashes, data loss
or disk-image corruption. Back up your data and use disposable copies of disk images.
The software is provided without warranty; see [LICENSE](../LICENSE).
