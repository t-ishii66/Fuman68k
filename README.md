---
title: "Fuman68k — Free Disk Operating System inspired by Human68k"
description: "Fuman68k is a free, MIT-licensed disk operating system for the Sharp X680x0 / X68000Z that targets the public Human68k DOS ABI. Early development version."
keywords: "Fuman68k, Human68k, X68000, X680x0, X68000Z, Sharp X68000, MC68000, 68000, m68k, operating system, DOS, disk operating system, Human68k compatible, DOS ABI, DOSCALL, IOCS, CONFIG.SYS, device driver, shell, XDF, floppy image, MAME, retro computing, homebrew, elf2x68k, cross compiler, open source, MIT, GitHub"
permalink: /
---

# Fuman68k 0.01 — development

**Free Disk Operating System inspired by Human68k** for X680x0 / X68000Z.
An independently implemented OS targeting the public Human68k DOS ABI.
This is an early development version, not complete Human68k compatibility.

<!-- SEO intro added by setup-github-pages; review and adjust -->

Fuman68k is for people who want to **boot their own X68000 program** without a
Human68k system disk, or who want to see how a **Human68k-compatible DOS** can be
implemented from scratch for the **MC68000**. The source covers the kernel,
the **DOS call** interface, **CONFIG.SYS** device-driver loading, a standalone
**shell**, and a tool that builds a bootable **XDF floppy image** for
**MAME**.

<!-- /SEO intro -->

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

## Startup configuration

To load device drivers at boot, place `CONFIG.SYS` in the root directory of the
boot drive and specify one driver per `DEVICE=` line. For example:

```ini
; Example driver name; supply your own compatible driver.
DEVICE=MYDRV.SYS
```

Place the driver on the disk too. `MYDRV.SYS` is a placeholder, not a bundled
driver. Arguments may follow the filename, as required by that driver's
instructions. DEVICE loading currently accepts Human68k HU-format driver files;
raw driver images are not supported. Compatibility with every Human68k driver
or every CONFIG.SYS directive is not guaranteed. CONFIG.SYS may be omitted when
no drivers need to be loaded.

Interactive startup executes `A:\AUTOEXEC.SH` if present, using SHELL script
syntax. PATH, environment and working-directory changes remain available at the
prompt. See the [shell reference](docs/shell.md) for examples and disk packaging.
CONFIG.SYS driver initialization runs before the shell's startup script.
`PROCESS=8 2 1` enables background tasks through the public task DOS calls;
see [background-task setup and limits](docs/tasks.md).

## Scope

The source includes the OS, a standalone shell, original disk-image tools,
and selected host tests. The shell supports basic commands and a finite script
subset including variables, arguments, if/for, and exit status.
See the [shell reference](docs/shell.md) and [known limitations](docs/LIMITATIONS.md).

GCC, make, Vim, MicroPython, SX-WINDOW, Human68k and firmware are **not bundled**.

## License

Original Fuman68k OS, SHELL and tools: **MIT**, see [LICENSE](LICENSE).
External SDK runtime code linked into generated SHELL binaries retains its own
licenses; see [THIRD_PARTY.md](THIRD_PARTY.md) and [license notices](LICENSES/index.md).
The project is not affiliated with or endorsed by Sharp or the Human68k rights holders.
