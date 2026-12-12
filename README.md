# Fuman68k 0.01 — development

**Free Disk Operating System inspired by Human68k** for X680x0 / X68000Z.
An independently implemented OS targeting the public Human68k DOS ABI.
This is an early development version, not complete Human68k compatibility.

**Fuman68k is under development. Use it at your own risk.** Bugs may cause crashes,
data loss or disk-image corruption. Back up your data and use disposable copies
of disk images. The software is provided without warranty; see [LICENSE](LICENSE).

![Fuman68k 0.01 startup screen](docs/images/boot.png)

Fuman68k 0.01 booting in MAME (MC68000, 10 MHz, 12 MiB RAM).

## Build

The supported build environment is **Ubuntu 24.04 LTS, x86_64 (amd64)**.
Docker is not required. Follow the complete [setup and build guide](docs/BUILD.md)
([日本語](docs/BUILD.ja.md)) to install the prerequisites and SDK, obtain the source,
and generate the disk image.

The guide uses elf2x68k SDK **20260602** (GCC 13.4.0, binutils 2.44,
Newlib 4.5.0.20241231). Host tests are optional and require additional packages.

The output is `build/fuman68k.xdf`, an original 2HD floppy image containing
Fuman68k and SHELL 0.7.0. No Human68k system disk, ROM, emulator, or parent
repository is required to compile/package it. An emulator needs separately
obtained firmware to run it. See [BUILD.md](docs/BUILD.md).

The SDK is an external dependency. Build instructions for other operating systems
and CPU architectures are not provided in this version.

## Build a bootable disk for your application

```sh
make PROGRAM=/absolute/path/DEMO.X OUTPUT=/absolute/path/demo.xdf
```

Use an MC68000-compatible Human68k HU-format `.X` program with an ASCII 8.3 name.
The original packager embeds the current Fuman kernel and your executable.
Applications remain separate works; see [licensing](THIRD_PARTY.md).

## Scope

The source includes the OS, a standalone shell, original disk-image tools,
and selected host tests. The shell supports basic commands and a finite script
subset including variables, arguments, if/for, and exit status.
Interactive startup executes `A:\AUTOEXEC.SH` if present, using the same
script syntax. Settings remain available at the prompt.
See the [shell reference](docs/shell.md) and [known limitations](docs/LIMITATIONS.md).

GCC, make, Vim, MicroPython, SX-WINDOW, Human68k and firmware are **not bundled**.

## License

Original Fuman68k OS, SHELL and tools: **MIT**, see [LICENSE](LICENSE).
External SDK runtime code linked into generated SHELL binaries retains its own
licenses; see [THIRD_PARTY.md](THIRD_PARTY.md) and [LICENSES/](LICENSES/).
The project is not affiliated with or endorsed by Sharp or the Human68k rights holders.
