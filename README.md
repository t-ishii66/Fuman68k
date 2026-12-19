---
title: "Fuman68k — Free Disk Operating System inspired by Human68k"
description: "Fuman68k is a free, MIT-licensed disk operating system for the Sharp X680x0 / X68000Z that targets the public Human68k DOS ABI. Early development version."
keywords: "Fuman68k, Human68k, X68000, X680x0, X68000Z, Sharp X68000, MC68000, 68000, m68k, operating system, DOS, disk operating system, Human68k compatible, DOS ABI, DOSCALL, IOCS, CONFIG.SYS, device driver, shell, XDF, floppy image, MAME, retro computing, homebrew, elf2x68k, cross compiler, open source, MIT, GitHub"
permalink: /
---

# Fuman68k 0.01 — development

[日本語](README.ja.md)

**Free Disk Operating System inspired by Human68k** for X680x0 / X68000Z.
An independently implemented OS targeting the public Human68k DOS ABI.
This is an early development version, not complete Human68k compatibility.

Fuman68k is for people who want to **boot their own X68000 program** without a
Human68k system disk, or who want to see how a **Human68k-compatible DOS** can be
implemented from scratch for the **MC68000**. The source covers the kernel,
the **DOS call** interface, **CONFIG.SYS** device-driver loading, a standalone
**shell**, and a tool that builds a bootable **XDF floppy image** for
**MAME**.

**Fuman68k is under development. Use it at your own risk.** Bugs may cause crashes,
data loss or disk-image corruption. Back up your data and use disposable copies
of disk images. The software is provided without warranty; see [LICENSE](LICENSE).

![Fuman68k 0.01 startup screen](docs/images/boot.png)

Fuman68k 0.01 booting in MAME (MC68000, 10 MHz, 2 MiB RAM).

This documentation describes the current development version. Future versions may change the implementation, specifications, controls or build procedures described here.

## Documentation

Each topic's procedures, specifications, limits and license guidance are kept
in one English document. Use its language link for the Japanese edition.

| Document | Contents |
| --- | --- |
| [Build and boot](docs/BUILD.md) | Ubuntu, SDK setup and XDF generation |
| [Tool XDFs](docs/XDF-GUIDE.md) | Add commands, arrange disks and configure startup |
| [SHELL](docs/shell.md) | Commands, environment, AUTOEXEC.SH and scripts |
| [Background tasks](docs/tasks.md) | PROCESS settings, task interfaces and limits |
| [FX-WINDOW](docs/fx-window.md) | Experimental 16-level grayscale desktop, two terminals, clipboard and Files browser |
| [SASI/SCSI transport checks](docs/storage.md) | Experimental read-only block access and diagnostic media; not resident drivers |
| [Canna and Japanese input](docs/canna.md) | Installation, FEP, Vim, diagnostics and distribution terms |
| [C development (reference)](docs/DEVTOOLS.md) | Not publicly reproducible; the complete reference tool set currently does not fit two XDFs with its notices. Layout, Hello World and licenses |
| [Compatibility and limits](docs/LIMITATIONS.md) | Supported scope and restrictions |
| [Changelog](CHANGELOG.md) | Changes by version |
| [External components and licenses](THIRD_PARTY.md) | Fuman/SDK terms and original notices |

## Build

The supported build environment is **Ubuntu 24.04 LTS, x86_64 (amd64)**.
Docker is not required. Follow the complete [setup and build guide](docs/BUILD.md)
to install the prerequisites and SDK, obtain the source,
and generate the disk image.

The guide uses elf2x68k SDK **20260602** (GCC 13.4.0, binutils 2.44,
Newlib 4.5.0.20241231). Host tests are optional and require additional packages.

The default output is `build/fuman68k.xdf`: one A-drive XDF containing
Fuman68k, SHELL, external `BIN/LS.X`, `BIN/CAT.X`, `BIN/VIM.X`, Vim help and
configuration, file-management commands `CP.X`, `MV.X`, `RM.X`, `MKDIR.X`,
`RMDIR.X`, [Human68k-style commands](docs/shell.md#human68k-style-commands), and license notices. Canna is optional and disabled by default.

The SDK and pinned public Vim sources are external build dependencies. The
build downloads and verifies the Vim sources and rebuilds the editor; no
Human68k system disk, ROM, emulator or parent repository is needed. Running
an emulator requires separately obtained firmware. Other build operating
systems and CPU architectures are not covered by this version.

To add Japanese input, use `make WITH_CANNA=1 OUTPUT=build/canna.xdf`.
This generates the boot disk `build/canna.xdf` for drive A and the dictionary
disk `build/canna-ime.xdf` for drive B. Keep B inserted while using Canna.
See [BUILD.md](docs/BUILD.md) for prerequisites and complete commands.

## Build a bootable disk for your application

```sh
make PROGRAM=/absolute/path/DEMO.X OUTPUT=/absolute/path/demo.xdf
```

Use an MC68000-compatible Human68k HU-format `.X` program with an ASCII 8.3 name.
The original packager embeds the current Fuman kernel and your executable.
Applications remain separate works; see [licensing](THIRD_PARTY.md).

When the application exits, Fuman enters the `Fuman68k>` recovery monitor,
which is separate from SHELL.X. See its [commands and execution limits](docs/shell.md#recovery-monitor).

## Build a usable command-line disk

The default disk already provides file listing, file display and editing:

```sh
ls BIN
ls -lF BIN
cat LICENSES/FUMAN.TXT
vim NOTES.TXT
```

See [command/tool XDF recipes](docs/XDF-GUIDE.md) for the minimum disk layout,
optional Canna A/B disks, additional tools and AUTOEXEC.SH configuration.
GCC and make are separate guest-development tools; they are not installed by
the default build.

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
prompt. Use `set` or `set NAME` to inspect the environment.
See the [shell reference](docs/shell.md) for examples and disk packaging.
CONFIG.SYS driver initialization runs before the shell's startup script.
`PROCESS=8 2 1` enables background tasks through the public task DOS calls;
see [background-task setup and limits](docs/tasks.md).

## Japanese text input

The optional Canna configuration puts the converter on A and dictionaries on B.
Its experimental resident FEP supports Japanese input in SHELL and Vim;
**Ctrl+Space** is the primary toggle. Installation, automatic startup, controls,
Vim settings, diagnostics, limits and licensing are covered together in the
[Canna guide](docs/canna.md).

## Experimental FX-WINDOW

An optional [FX-WINDOW desktop build](docs/fx-window.md) provides
16-level grayscale graphical windows, two independent SHELL sessions, text copy/paste,
a Files browser and optional Canna
Japanese input. Its boot disk includes LS, CAT and Vim; run `vim NOTES.TXT`
inside a terminal without a separate Vim disk. The guide describes setup, controls,
tested configurations and current limits. It does not replace the default console.

## Scope

The source includes the OS, a standalone shell, Canna integration, original disk-image tools,
and selected host tests. The shell supports basic commands and a finite script
subset including variables, arguments, if/for, and exit status.
See the [shell reference](docs/shell.md) and [known limitations](docs/LIMITATIONS.md).

GCC, make, MicroPython, SX-WINDOW, Human68k and firmware are **not bundled**.
Vim3 is rebuilt from public sources when generating the standard command disk.

## License

The original OS, SHELL and tools are MIT licensed; see [LICENSE](LICENSE).
Vim3, Canna, dictionaries, SDK components and separately supplied tools retain their
own terms. [External components and licenses](THIRD_PARTY.md) links to each
topic's guidance and original notices. This project is not affiliated with or
endorsed by Sharp or the Human68k rights holders.
