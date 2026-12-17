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

Fuman68k 0.01 booting in MAME (MC68000, 10 MHz, 12 MiB RAM).

This documentation describes the current development version. Future versions may change the implementation, specifications, controls or build procedures described here.

## Documentation

Start with **Build** to boot Fuman, **Command/tool disks** to add commands,
or **C development** to compile programs inside Fuman. External tools such as
GCC, make and Vim are supplied separately; the recipes explain the required
inputs and license notices. A dash means no separate Japanese edition is available.

| Topic and contents | English | 日本語 |
| --- | --- | --- |
| **Build** — Ubuntu setup, SDK, source checkout, XDF generation and booting | [Build guide](docs/BUILD.md) | [ビルドガイド](docs/BUILD.ja.md) |
| **Command/tool disks** — add LS.X/VIM.X, choose Canna or no Canna, use A/B disks | [XDF recipes](docs/XDF-GUIDE.md) | [ツール入りXDF](docs/XDF-GUIDE.ja.md) |
| **C development** — GCC.X/MAKE.X toolchain, headers/libraries, Hello World and Makefile | [Development tools](docs/DEVTOOLS.md) | [開発ツールとHello World](docs/DEVTOOLS.ja.md) |
| **SHELL** — commands, environment, scripts and AUTOEXEC.SH | [Shell reference](docs/shell.md) | — |
| **Background tasks** — CONFIG.SYS PROCESS settings, task interfaces and limits | [Task reference](docs/tasks.md) | — |
| **Japanese input** — Canna, Ctrl+Space, resident FEP, Vim settings and Shift-JIS | [Canna guide](docs/canna.md) | [Cannaガイド](docs/canna.ja.md) |
| **Compatibility and limits** — current supported scope and restrictions | [Known limitations](docs/LIMITATIONS.md) | — |
| **Release changes** — changes recorded for published versions | [Changelog](CHANGELOG.md) | — |
| **License boundaries** — original code, external dependencies and redistribution | [Third-party components](THIRD_PARTY.md) | — |
| **License notices** — SDK/runtime notices and links to original terms | [Notice index](LICENSES/index.md) | — |
| **Canna/dictionary licenses** — terms and notices to retain when distributing | [Canna terms](LICENSES/CANNA.md) | [日本語併記](LICENSES/CANNA.md) |
| **Development-tool licenses** — GCC, make, Vim and supporting components | [Tool terms](LICENSES/DEVTOOLS.md) | [日本語併記](LICENSES/DEVTOOLS.md) |
| **Fuman license** — MIT terms for original OS, SHELL and tools | [MIT license](LICENSE) | — |

## Build

The supported build environment is **Ubuntu 24.04 LTS, x86_64 (amd64)**.
Docker is not required. Follow the complete [setup and build guide](docs/BUILD.md)
([日本語](docs/BUILD.ja.md)) to install the prerequisites and SDK, obtain the source,
and generate the disk image.

The guide uses elf2x68k SDK **20260602** (GCC 13.4.0, binutils 2.44,
Newlib 4.5.0.20241231). Host tests are optional and require additional packages.

The output is `build/fuman68k.xdf`, an original 2HD floppy image containing
Fuman68k, SHELL 0.7.0, `BIN/CANNA.X`, standard Japanese conversion dictionaries
and their license notices. These fit on one 1,261,568-byte XDF.
No Human68k system disk, ROM, emulator, or parent
repository is required to compile/package it. An emulator needs separately
obtained firmware to run it. See [BUILD.md](docs/BUILD.md).

The SDK and pinned Canna source are external build dependencies. The standard
build downloads Canna from its official release and verifies its checksum. Build instructions for other operating systems
and CPU architectures are not provided in this version.

## Build a bootable disk for your application

```sh
make PROGRAM=/absolute/path/DEMO.X OUTPUT=/absolute/path/demo.xdf
```

Use an MC68000-compatible Human68k HU-format `.X` program with an ASCII 8.3 name.
The original packager embeds the current Fuman kernel and your executable.
Applications remain separate works; see [licensing](THIRD_PARTY.md).

## Build a usable command-line disk

See [command/tool XDF recipes](docs/XDF-GUIDE.md) for adding Human68k `.X` tools
such as LS.X, CAT.X and VIM.X under BIN, choosing Canna or no Canna, setting
AUTOEXEC.SH, and splitting a development environment across A/B floppies.
External tools are separately supplied; standard `make` does not install them.
Including CANNA.X does not automatically install its resident FEP.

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

## Japanese text input

The standard disk includes `A:\BIN\CANNA.X` and standard dictionaries.
The standalone converter remains available:

```text
A:\BIN\CANNA.X
A:\BIN\CANNA.X -o JAPAN.TXT
```

Enter romaji such as `nihongo`, select candidates by number, and use `:q` to
exit. Output files must be new; confirmed text is saved as Shift-JIS.

An **experimental DOS-console FEP** can instead remain active while SHELL or
an application runs. Put this in `A:\CONFIG.SYS`, then reboot:

```text
PROCESS=8 2 1
```

Install from SHELL, or put the installation line in `A:\AUTOEXEC.SH`:

```text
A:\BIN\CANNA.X --install
```

Installation returns to SHELL. `A:\BIN\CANNA.X --status` reports installation.
The provisional primary ON/OFF key is **Ctrl+Space**.
`Ctrl+\` (`Ctrl+¥` on JIS) remains an alternative.
Type romaji, press Space to convert or cycle candidates, then
Enter to commit. Enter commits without a newline; a subsequent Enter submits
the line. Esc returns candidates to reading, then cancels reading; with empty
preedit it turns the FEP off and passes Esc to the application.

HELP also toggles the resident console FEP. In MPX68K, set System → Key
Remapping → F11 → Help and press F11 (Fn+F11 on keyboards with media keys).
While the FEP is installed, HELP is reserved for this purpose. This provides a
toggle on hosts that do not forward Control. After removal, HELP has its normal
function-key behavior.


For the current X68000 Vim3 build, run `:set kt=1` **before entering Japanese**
to initialize Shift-JIS handling. On 8.3 disks, `:set nobackup nowritebackup`
avoids unsupported backup filenames. These can be applied at boot with this
optional line in `AUTOEXEC.SH`:

```sh
export VIMINIT='set kt=1 nobackup nowritebackup'
```

In Vim, enter Insert mode before enabling the FEP. Turn it off before returning
to Normal mode; Esc with empty preedit also switches it off and reaches Normal.
Switching DOS input to another foreground process resets composition and Japanese
mode to off. Return to SHELL and run `A:\BIN\CANNA.X --remove` to stop the
resident worker. Pending input is discarded; the FEP can then be installed again.

This FEP supports the Fuman DOS console. Short Japanese input and saving with
SHELL and the current native Vim3 have been tested on MC68000 with 2 MiB and
12 MiB. Larger sessions need more free memory. Vim compatibility is limited to the current
native Vim3 build (277,386 bytes), not arbitrary Vim versions. Direct IOCS input,
Human68k-standard FEP control, FX-WINDOW integration and learning are not supported.
The standard dictionaries occupy about 715 KiB; remaining XDF capacity depends
on the build and is printed by the image builder. See the [Canna guide](docs/canna.md).

## Scope

The source includes the OS, a standalone shell, Canna integration, original disk-image tools,
and selected host tests. The shell supports basic commands and a finite script
subset including variables, arguments, if/for, and exit status.
See the [shell reference](docs/shell.md) and [known limitations](docs/LIMITATIONS.md).

GCC, make, Vim, MicroPython, SX-WINDOW, Human68k and firmware are **not bundled**.

## License

Original Fuman68k OS, SHELL and tools: **MIT**, see [LICENSE](LICENSE).
Canna, Pubdic+ dictionaries and external SDK runtime code retain their original
licenses; see [THIRD_PARTY.md](THIRD_PARTY.md) and [license notices](LICENSES/index.md).
The project is not affiliated with or endorsed by Sharp or the Human68k rights holders.

Canna uses the Canna Project/NEC permission terms; Pubdic+ dictionaries have
their own terms. They are not relicensed under Fuman MIT. See the
[Canna license summary and original terms](LICENSES/CANNA.md), including notices
to retain when distributing a Canna-enabled XDF.

For a guest C-development image with GCC.X, MAKE.X and Vim, see
[the development recipe and Hello World](docs/DEVTOOLS.md), including
[component licensing](LICENSES/DEVTOOLS.md). Tools are separately supplied.
