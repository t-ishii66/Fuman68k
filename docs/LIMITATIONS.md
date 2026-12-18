# Known limitations: 0.01

[日本語](LIMITATIONS.ja.md)

This is a development version targeting MC68000 and Human68k DOS/IOCS
application interfaces. Full Human68k application compatibility is not guaranteed.

- Foreground execution is the default. CONFIG.SYS PROCESS enables bounded
  background-task scheduling; see [task limits](tasks.md). This is not a Unix
  process model or POSIX shell compatibility.
- SHELL 0.7.0 supports the scripting subset described in the [shell reference](shell.md).
  Command history is not available in this version.
- The resident Canna FEP is experimental. SHELL and native Vim3 input/saving have
  been tested for short text on MC68000 with 2 MiB and 12 MiB. Larger sessions need
  additional free memory. Its Vim compatibility
  target is the current native Vim3 build (277,386 bytes). It requires PROCESS
  scheduling and a writable dictionary copy. Ctrl+Space is the provisional primary ON/OFF key; HELP and Ctrl+backslash
  (Ctrl+¥ on JIS) remain alternatives. Switching foreground DOS input ownership resets it to off, and
  removal with `A:\BIN\CANNA.X --remove` discards pending input. Direct IOCS input, Human68k-standard KNJCTRL/FEP
  control, FX-WINDOW integration and learning are not implemented. See [Canna](canna.md).
- File DOS paths accept `/` and `\` separators. EXEC retains attached DOS
  `/option` syntax: use `A:/BIN/APP`, `BIN/APP.X`, or `BIN\APP` for unambiguous
  program paths. An extensionless relative `BIN/APP` can be interpreted as a
  program plus attached options. Missing explicit paths are not retried as a
  different program.
- General HDD filesystem write/create support is incomplete.
- GCC, make, Vim, Python and tar/zip/lha application packages are not bundled.
- Firmware/ROM, Human68k and third-party GUI/driver packages require separate
  acquisition under their own terms. The MIT license does not cover them.

Use this development version at your own risk. Bugs may cause crashes, data loss
or disk-image corruption. Back up your data and use disposable copies of disk images.
The software is provided without warranty; see [LICENSE](../LICENSE).
