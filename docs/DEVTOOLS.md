# Guest tools and reference C-development configuration

[日本語](DEVTOOLS.ja.md). This is a development-version recipe; behavior and
procedures may change. See [Ubuntu setup](BUILD.md) and [tool XDF basics](XDF-GUIDE.md).

In this guide:

- [Scope and inputs](#inputs)
- [Capacity limits](#capacity)
- [Layout and build templates](#host)
- [Hello World](#hello)
- [Licenses and redistribution](#licenses)
- [Original sources](#sources)

<a id="inputs"></a>

## Scope and required inputs

The standard `make` builds a bootable A disk with SHELL.X and external
`A:\BIN\LS.X`, `CAT.X` and `VIM.X`. LS and CAT are original MIT programs.
Vim is rebuilt from checksum-pinned public Vim 3.0 and x68.7 port sources with
the Ubuntu SDK; no prebuilt editor executable is used. See [Ubuntu setup](BUILD.md).

Use `ls BIN`, `ls -lF BIN`, `cat FILE` and `vim FILE`. Vim's `:help` reads
`A:\BIN\VIM.HLP`; save and exit with `:wq`. The editor chooses console or
FX terminal settings automatically and respects a supplied `VIMINIT`.
This legacy editor supports Shift-JIS/EUC Japanese text, not modern UTF-8 Vim.

The generated `build/optional/vim/package/` contains BIN files and original
LICENSES notices. `build/optional/vim/source.tar.gz` contains the complete
prepared sources, original port differences, adapters and `REBUILD.py`;
`BUILD.json` records input hashes, changes, SDK and build commands. Keep these
host-side materials with distributed editor images. Extract the source bundle
and run `python3 REBUILD.py` with the matching SDK on PATH to rebuild offline.
The build also accepts `VIM_ARCHIVE` and `VIM_PORT_ARCHIVE` for separately
downloaded, checksum-matching archives.

**The GCC/make configuration below remains a reference template.** Its modified
compiler/make executables, matching complete port sources and build instructions
do not currently have a public reproduction kit. Standard `make` does not
acquire or install GCC.X or MAKE.X. The Ubuntu `m68k-xelf-gcc` SDK is a host tool,
not the guest GCC.X. Upstream source links identify provenance, not these
modified guest builds.

The reference small-C configuration uses GCC 1.30 Tool#2 patchlevel 8-derived
driver/CPP, GCC 1.42-derived CC1, a GNU make 3.79 human68k-1.4-derived port,
native X68000 Vim3, HAS060X 2.0.3, HLKX 1.1.0, PD LIBC 1.1.32 and matching LIBGNU.
The compiler/make builds require their matching port changes. Vim is supplied by the standard public source build described above.
Do not substitute arbitrary binaries or library versions based only on filenames.

| Disk path | Contents |
| --- | --- |
| A:\SHELL.X | Fuman shell, supplied by the image builder |
| A:\BIN | Standard LS.X, CAT.X, VIM.X; reference GCC_CPP.X, GCC_CC1.X, MAKE.X |
| B:\BIN | GCC.X, HAS060X.X, HLKX.R |
| B:\INCLUDE | Matching C headers and assembler definitions |
| B:\LIB | LIBC.A including CRT, and LIBGNU.A |
| B:\WORK\HELLO | HELLO.C, MAKEFILE and generated HELLO.X |
| B:\TMP | Compiler temporary files |
| LICENSES on each disk | Notices for its tools and linked runtime |

GCC.X alone is insufficient. The complete preprocessor/compiler/assembler/linker/
CRT/header/library chain is required. This is a small MC68000 C example, not a
complete C++, POSIX/Linux or X68000 graphics-library environment.

<a id="capacity"></a>

## Capacity boundary

The complete named reference tool set **does not fit the current two XDFs with
its notices**. Reference disk A had only about 1 KiB free before adding notices;
even the automatically included Fuman/SDK notices exceed that space. Canna plus
this compiler set also cannot share two floppies. The
[Canna-plus-Vim two-disk recipe](canna.md#editing-disks) is for editing only.

This repository does not yet supply public reproduction inputs or a layout
that fits this complete tool set and its required notices into two images.
The placement and commands below are **reference templates for a separately
provided alternative tool profile that fits, including its notices**. They are
not a ready-to-run installer for the named reference kit. The image builder has
no option to omit its automatic notices to bypass capacity limits.

<a id="host"></a>

## Host-side reference templates

For a separately prepared tool profile that fits, start without Canna.
Keep Japanese-editing and C-development configurations separate; the complete
named compiler set plus Canna does not fit two floppies.

```sh
make parts
mkdir -p build/dev-a/BIN build/dev-a/LICENSES
mkdir -p build/dev-b/BIN build/dev-b/INCLUDE build/dev-b/LIB
mkdir -p build/dev-b/WORK/HELLO build/dev-b/TMP build/dev-b/LICENSES
```

In this example `$HOME/fuman-devkit` is **your separately prepared input**, not a
folder shipped by Fuman:

```sh
cp "$HOME/fuman-devkit/bin/GCC_CPP.X" build/dev-a/BIN/
cp "$HOME/fuman-devkit/bin/GCC_CC1.X" build/dev-a/BIN/
cp "$HOME/fuman-devkit/bin/MAKE.X" build/dev-a/BIN/
cp "$HOME/fuman-devkit/bin/GCC.X" build/dev-b/BIN/
cp "$HOME/fuman-devkit/bin/HAS060X.X" build/dev-b/BIN/
cp "$HOME/fuman-devkit/bin/HLKX.R" build/dev-b/BIN/
cp -a "$HOME/fuman-devkit/include/." build/dev-b/INCLUDE/
cp "$HOME/fuman-devkit/lib/LIBC.A" build/dev-b/LIB/
cp "$HOME/fuman-devkit/lib/LIBGNU.A" build/dev-b/LIB/
cp -a examples/hello/. build/dev-b/WORK/HELLO/
cp -a "$HOME/fuman-devkit/notices/a/." build/dev-a/LICENSES/
cp -a "$HOME/fuman-devkit/notices/b/." build/dev-b/LICENSES/
```

Prepare notices/a and notices/b with original notices for each disk's tools and
linked runtimes, using 8.3 names. Also retain Fuman/SDK notices as described in
the [XDF guide](XDF-GUIDE.md). Keep corresponding sources, patches, build scripts
and required original archives, together with the complete set of notices,
alongside distributed XDFs in the host-side release. This does not disable the
basic notices automatically included inside each image. Read [development-tool licenses](#licenses).

The current `--tree` accepts ASCII 8.3 names at every level. Some library
packages have longer names: use a small-C profile whose referenced files fit
that constraint. Do not mechanically rename headers or libraries; that can break
include/link references. Arbitrary complete library trees cannot be assumed to
work with this recipe; unsupported names require an appropriate packaging method.

Create A's startup file. These variables apply to the named port and layout:

```sh
cat > build/dev-a/AUTOEXEC.SH <<'EOF'
path 'B:\BIN;A:\BIN'
export include='B:\INCLUDE'
export lib='B:\LIB'
export GCC_EXEC_PREFIX='A:\BIN\'
export GCC_AS='B:\BIN\HAS060X.X'
export GCC_LINK=HLKX.R
export TEMP='B:\TMP'
export TMP='B:\TMP'
export temp='B:\TMP'
export MAKE_SHELL='A:\SHELL.X'
export SHELL='A:\SHELL.X'
B:
cd B:\WORK\HELLO
EOF
make image WITH_CANNA=0 TREE=build/dev-a OUTPUT=build/dev-a.xdf
make image WITH_CANNA=0 TREE=build/dev-b OUTPUT=build/dev-b.xdf
```

B also contains boot files, but use A as drive 0 and B as drive 1. Capacity
failure is an error; leave B space for edited files, outputs and temporary data.
Do not remove necessary notices or runtime files to force a fit. Do not add
Canna to this two-disk compiler layout. Prepare separate
[Japanese-editing disks](canna.md#editing-disks) instead.

<a id="hello"></a>

## Compile Hello World with a tool profile that fits

After preparing a tool profile that meets the conditions above, insert both
disks and reset. At B:\WORK\HELLO run:

```text
gcc -v
make
HELLO.X
make
```

HELLO.X should print `Hello, Fuman68k!` and return zero. The second make should
avoid rebuilding unchanged input. Compilation on a 10 MHz machine can take time;
this recipe makes no new timing guarantee.

The original MIT [HELLO.C](../examples/hello/HELLO.C) uses stdio:

```c
#include <stdio.h>

int main(void)
{
    puts("Hello, Fuman68k!");
    return 0;
}
```

Copy the accompanying [MAKEFILE](../examples/hello/MAKEFILE):

```make
.SUFFIXES:
MAKEFLAGS += -r
CC = gcc
CFLAGS = -O
HDRDIR = B:/INCLUDE

all: HELLO.X

HELLO.X: HELLO.C MAKEFILE $(HDRDIR)/STDIO.H
	$(CC) $(CFLAGS) -o $@ HELLO.C
```

The recipe starts with a **TAB**, as in the supplied file. Implicit-rule
suppression is appropriate for this explicit example, not every project.
The selected old make does not support `-B`; use `make -W HELLO.C` when needed.
For the standard native Vim3 port, edit with `vim HELLO.C`, save
with `:wq`, then make and run again. General shell pipes/redirection are not supported.

Lookup errors suggest missing .X files/PATH; STDIO.H errors suggest include
setup; link errors require checking matching LIBC/CRT/LIBGNU and assembler/linker.
The samples are MIT, while tool redistribution and linked-library terms remain
separate. This recipe does not certify arbitrary guest toolchains.

<a id="licenses"></a>

## Licenses and redistribution

A development-tool XDF combines separately supplied programs at build time; it
does not relicense them under Fuman's MIT license. For versions other than those
listed here, check that version's original terms. Fetching tools during a build
does not remove their redistribution requirements when distributing the image.

| Component | Reference version and terms | Retain with the image or release |
| --- | --- | --- |
| Fuman, SHELL, LS, CAT, Vim adapters and Hello World examples | MIT | LICENSE, copyright and permission notice |
| GCC driver/CPP | Port derived from GCC 1.30 Tool#2 / gcc1p p8; a GPL-2.0-or-later combination | COPYING, source notices, complete corresponding port sources, changes and build instructions |
| GCC CC1 | Derived from GCC 1.42; GNU GPL with the original source's version designation and COPYING | Corresponding sources, instructions to regenerate generated sources, port changes and COPYING |
| GNU make | Derived from 3.79 human68k-1.4; GPL, with separate LGPL terms for components such as the included glob | COPYING, COPYING.LIB and other applicable notices, corresponding modified sources and build instructions |
| Vim3 | Derived from Vim 3.0 / x68.7; the original uganda.txt public-domain statement, source and port notices | uganda.txt, author and porter documents, and linked-runtime notices; do not substitute modern Vim terms |
| HAS060X | 2.0.3; its own terms inherited from HAS060's distribution rules | Original and modified-version explanations and required original archives; do not assume MIT or GPL |
| HLKX | 1.1.0; its own terms inherited from HLK's distribution rules | Original terms and required archive contents; commercial distribution is prohibited, while distribution expenses are permitted |
| PD LIBC, CRT and headers | Project LIBC 1.1.32; the original PDS declaration | The selected version's README and individual file notices; check separate terms for added files |
| p8 LIBGNU | GPL-2.0-or-later and the runtime-linking exception supplied with that version | COPYING, the original libgcc README, exception and corresponding sources; do not substitute the modern GCC exception |
| Optional supplemental headers | For example, kg68k/cheaders is 0BSD | Original notices for the selected version and terms of additional files |
| SDK runtime linked into the tools | elf2x68k BSD-family terms, individual Newlib terms, and GCC runtime GPL with the applicable exception | Notices for the versions actually linked; distinguish the Ubuntu SDK from the old guest LIBGNU |
| Optional Canna | Canna Project / NEC, Pubdic+ and other applicable notices | [Canna's original notices and terms](canna.md#licenses) |

A license name alone is insufficient when distributing GNU executables. Follow
the applicable license's method for providing corresponding sources, changes and
build materials. This configuration uses a complete source bundle alongside the
XDFs; a link to a different upstream version is not a substitute for matching
corresponding sources. Include complete notices, corresponding sources and
required original archives in the host-side release archive with the XDFs.
The builder automatically adds basic Fuman and selected-SDK notices to every
image. There is no option to omit these to bypass capacity limits. Also follow
the notice-placement requirements of each additional tool.

The complete reference tool set has no room for these basic notices in its
current two-image layout. See the [capacity boundary](#capacity).
Until a redistributable tool profile that fits is supplied separately, this is
not a ready-to-run or ready-to-distribute development kit.

Example host-side release layout, containing the files actually supplied:

```text
release/
  dev-a.xdf
  dev-b.xdf
  LICENSES/           # Original terms for each component
  SOURCES/           # Matching sources, changes and regeneration instructions
  BUILD/             # Build scripts, versions and required SDK instructions
  ORIGINAL/          # Complete original archives required by distribution terms
  COMPONENTS.TXT     # Versions, provenance URLs, hashes and local modifications
```

This table describes a development-version reference configuration. The whole
kit is not unconditionally MIT licensed or commercially redistributable. In
particular, HLK retains its noncommercial-distribution conditions. Replacing it
with another linker also requires compatibility tests.

The license of HELLO.C or other original user source is separate from the
compiler's license. For HELLO.X, check the actual terms and exceptions of its
linked CRT, LIBC and LIBGNU. Vim3's old public-domain statement does not cover its
separately linked SDK runtime; PD LIBC's PDS declaration does not cover arbitrary
added files. The current GCC Runtime Library Exception cannot automatically be
applied to a different, older runtime. This summary does not replace the original
terms.

<a id="sources"></a>

## Original sources and provenance

- [gcc1p source and licensing](https://github.com/kg68k/gcc1p) and [p8](https://github.com/kg68k/gcc1p/releases/tag/p8)
- [GNU make source archives](https://ftp.gnu.org/gnu/make/) — guest port changes require their own matching source
- [Vim 3.0 original source archive](https://ftp.nluug.nl/pub/vim/unix/vim-3.0.tar.gz) and [x68.7 port source distribution](https://www.vector.co.jp/download/file/x68/writing/fh052129.html) — the build retains original author/porter notices and records both archive hashes
- [HAS060X distribution terms](https://github.com/kg68k/has060xx#license)
- [HLKX distribution terms](https://github.com/kg68k/hlkx#license)
- [Project LIBC source and original PDS statement](https://github.com/kg68k/libc-src#license)
- [Supplemental headers](https://github.com/kg68k/cheaders#license)
- [Fuman and SDK component boundaries](../THIRD_PARTY.md)
