# License boundaries and external components

[日本語](THIRD_PARTY.ja.md)

The original OS, standalone SHELL, FX-WINDOW, disk packager and tests in this repository
are licensed under MIT. MIT does not replace another author's license.

The kernel uses `-nostdlib` and its own linker specifications. The normal SHELL
build and the optional FX-WINDOW launcher/server use the external elf2x68k
SDK's startup code, DOS/IOCS wrappers, Newlib
and compiler support. The original notices are retained in LICENSES/:

| Component | Tested version | Notices |
| --- | --- | --- |
| elf2x68k CRT/wrappers | 20260602 | [BSD-style terms](LICENSES/elf2x68k-src-LICENSE.txt) |
| Newlib | 4.5.0.20241231 | [component notices](LICENSES/COPYING.NEWLIB-4.5.0.20241231.txt) |
| GCC runtime/support, where linked | 13.4.0 | [GPLv3](LICENSES/GCC-13.4.0-COPYING3.txt), [Runtime Library Exception 3.1](LICENSES/GCC-13.4.0-COPYING.RUNTIME.txt) |

## Topic-specific components

Canna's engine, dictionaries, integration changes, original notices and
redistribution guidance are covered in the [Canna guide](docs/canna.md#licenses).
Separately supplied guest GCC/make/Vim and supporting tools are covered in the
[development-tool guide](docs/DEVTOOLS.md#licenses). They are not relicensed by
Fuman's MIT license.

## SDK and generated images

SDK source and release: https://github.com/yunkya2/elf2x68k/tree/20260602
The original compiler/SDK archive is not redistributed in this repository.
The image packager automatically includes Fuman's MIT notice and the selected
SDK runtime notices in every generated image, including no-Canna and custom
application disks. Identical notices supplied in a tree are kept once; conflicting
contents under reserved notice names are rejected. Additional applications and
libraries can require other notices and source materials: provide these
separately under their actual terms. Generated binaries should be distributed
together with all applicable notices.
The GCC runtime exception is subject to its own conditions; it is not a license
for unrelated legacy compilers or applications.

GCC/make/Vim/MicroPython application packages, HAS/HLK, PD library collections,
SX-WINDOW, Human68k, COMMAND/ED, ROM/SRAM and emulator configurations are not
included in this release. They retain their respective terms when separately used.
A game merely packaged as a separate executable with Fuman is not re-licensed
under MIT by this repository; its author determines its license.
