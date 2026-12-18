# Reference guest C-development configuration

[日本語](DEVTOOLS.ja.md). This is a development-version recipe; behavior and
procedures may change. See [Ubuntu setup](BUILD.md) and [tool XDF basics](XDF-GUIDE.md).

## Scope and required inputs

**Reference configuration: it cannot currently be reproduced from the public
Fuman materials alone.** The modified GCC, make and Vim executables, complete
matching port sources and build instructions used for this configuration do not
yet have a public distribution location. The commands below are templates that also require a matching alternative
tool profile satisfying the capacity boundary below. The [license source links](../LICENSES/DEVTOOLS.md#sources)
identify upstream provenance; they do not supply those modified builds.

Standard `make` does **not** acquire or install GCC.X, MAKE.X or VIM.X. Supply a
matching guest tool set separately. This repository does not yet contain the
complete port sources or an automatic download/rebuild installer for that set.
An upstream legacy binary is not necessarily the modified build used here.
The Ubuntu `m68k-xelf-gcc` SDK is a host tool, not the guest GCC.X.

The reference small-C configuration uses GCC 1.30 Tool#2 patchlevel 8-derived
driver/CPP, GCC 1.42-derived CC1, a GNU make 3.79 human68k-1.4-derived port,
native X68000 Vim3, HAS060X 2.0.3, HLKX 1.1.0, PD LIBC 1.1.32 and matching LIBGNU.
The compiler/make/Vim builds include port changes such as Newlib adaptation.
Do not substitute arbitrary binaries or library versions based only on filenames.

| Disk path | Contents |
| --- | --- |
| A:\SHELL.X | Fuman shell, supplied by the image builder |
| A:\BIN | GCC_CPP.X, GCC_CC1.X, MAKE.X |
| B:\BIN | GCC.X, HAS060X.X, HLKX.R, VIM.X; optionally CAT.X etc. |
| B:\INCLUDE | Matching C headers and assembler definitions |
| B:\LIB | LIBC.A including CRT, and LIBGNU.A |
| B:\WORK\HELLO | HELLO.C, MAKEFILE and generated HELLO.X |
| B:\TMP | Compiler temporary files |
| LICENSES on each disk | Notices for its tools and linked runtime |

GCC.X alone is insufficient. The complete preprocessor/compiler/assembler/linker/
CRT/header/library chain is required. This is a small MC68000 C example, not a
complete C++, POSIX/Linux or X68000 graphics-library environment.

## Capacity boundary

The complete named reference tool set **does not fit the current two XDFs with
its notices**. Reference disk A had only about 1 KiB free before adding notices;
even the automatically included Fuman/SDK notices exceed that space. Canna plus
this compiler set also cannot share two floppies. The
[Canna-plus-Vim two-disk recipe](XDF-GUIDE.md#editing-disks) is for editing only.

This repository does not yet supply public reproduction inputs or a layout
that fits this complete tool set and its required notices into two images.
The placement and commands below are **reference templates for a separately
provided alternative tool profile that fits, including its notices**. They are
not a ready-to-run installer for the named reference kit. The image builder has
no option to omit its automatic notices to bypass capacity limits.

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
cp "$HOME/fuman-devkit/bin/VIM.X" build/dev-b/BIN/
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
basic notices automatically included inside each image. Read [development-tool licenses](../LICENSES/DEVTOOLS.md).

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
export VIMINIT='set kt=1 nobackup nowritebackup'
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
[Japanese-editing disks](XDF-GUIDE.md#editing-disks) instead.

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
For the named native Vim3 port, edit with `vim -n -T builtin_x68k HELLO.C`, save
with `:wq`, then make and run again. General shell pipes/redirection are not supported.

Lookup errors suggest missing .X files/PATH; STDIO.H errors suggest include
setup; link errors require checking matching LIBC/CRT/LIBGNU and assembler/linker.
The samples are MIT, while tool redistribution and linked-library terms remain
separate. This recipe does not certify arbitrary guest toolchains.
