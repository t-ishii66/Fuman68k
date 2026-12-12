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

SDK source and release: https://github.com/yunkya2/elf2x68k/tree/20260602
The original compiler/SDK archive is not redistributed in this repository.
Generated binaries should be distributed together with applicable notices.
The GCC runtime exception is subject to its own conditions; it is not a license
for unrelated legacy compilers or applications.

GCC/make/Vim/MicroPython application packages, HAS/HLK, PD library collections,
SX-WINDOW, Human68k, COMMAND/ED, ROM/SRAM and emulator configurations are not
included in this release. They retain their respective terms when separately used.
A game merely packaged as a separate executable with Fuman is not re-licensed
under MIT by this repository; its author determines its license.
