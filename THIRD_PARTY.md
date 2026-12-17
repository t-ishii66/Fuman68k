# License boundaries and external components

The original OS, standalone SHELL, disk packager and tests in this repository
are licensed under MIT. MIT does not replace another author's license.

The kernel uses `-nostdlib` and its own linker specifications. The normal SHELL
build uses the external elf2x68k SDK's startup code, DOS/IOCS wrappers, Newlib
and compiler support. The original notices are retained in LICENSES/:

| Component | Tested version | Notices |
| --- | --- | --- |
| elf2x68k CRT/wrappers | 20260602 | [BSD-style terms](LICENSES/elf2x68k-src-LICENSE.txt) |
| Newlib | 4.5.0.20241231 | [component notices](LICENSES/COPYING.NEWLIB-4.5.0.20241231.txt) |
| GCC runtime/support, where linked | 13.4.0 | [GPLv3](LICENSES/GCC-13.4.0-COPYING3.txt), [Runtime Library Exception 3.1](LICENSES/GCC-13.4.0-COPYING.RUNTIME.txt) |

The standard interactive disk also includes Canna 3.8p1 and the standard
Pubdic+ dictionaries. Their source is fetched from the official pinned release
at build time; generated files retain their own conditions:

| Component | Notices in the disk image | Upstream conditions |
| --- | --- | --- |
| Canna local engine | `LICENSES/CANNA.TXT` | [Canna Project/NEC permission](https://github.com/canna-input/canna/blob/release-3.8p1/COPYRIGHT) |
| Pubdic+ dictionaries | `LICENSES/PUBDIC.TXT` | [Pubdic+ permission](https://github.com/canna-input/canna/blob/release-3.8p1/dic/ideo/pubdic/COPYRIGHT) |

The GPL canuum frontend and zipcode generation tools are not used by this build.
The build reduces Canna's dictionary cache from 5120 to 512 entries in a
verified temporary copy of `lib/RK/context.c`; the fetched source stays unchanged.
The generated manifest records original and compiled source hashes.
Canna's name and NEC/contributor names do not imply endorsement. Original
copyright, permission and warranty notices are included with generated files.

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

[Canna and dictionary license summary / 日本語](LICENSES/CANNA.md) describes the included components, original notices and distribution conditions.

Separately supplied guest GCC/make/Vim and supporting tools: [development-tool license summary / 日本語](LICENSES/DEVTOOLS.md).
