# Build a useful command-line XDF

[日本語](XDF-GUIDE.ja.md). Run host commands below on Ubuntu from the Fuman source
folder, after [SDK setup](BUILD.md). Guest commands run inside Fuman.

This documentation describes the current development version. Future versions may change the implementation, specifications, controls or build procedures described here.

## Choose a configuration

| Build | SHELL.X | CANNA.X and dictionaries | External LS.X / VIM.X / development tools |
| --- | --- | --- | --- |
| `make` | Yes | Included; FEP is not automatically installed | Not included |
| `make WITH_CANNA=0 OUTPUT=build/minimal.xdf` | Yes | Not included | Not included |
| `make PROGRAM=/path/DEMO.X OUTPUT=build/demo.xdf` | DEMO.X starts instead | Not included by default | Only what you add |
| Custom `--tree` image below | Yes | Only if the Canna package is copied into the tree | Only the files you supply |

`ls`, `pwd`, `cd`, `echo`, `path` and `help` are shell builtins. Current-directory
`ls -l`, `ls -F` and `ls -lF` also work without LS.X. Other ls options/path operands
are delegated to an external LS.X and depend on that program's compatibility.
Vim, cat, gcc and make are external programs, not builtins. Installing the Linux
cross SDK does **not** install guest development tools.

## 1. Prepare a directory tree

Use a fresh staging directory for each configuration; stale files can otherwise
leave Canna or other tools in a supposedly minimal image.

```sh
make parts
mkdir -p build/cli-root/BIN build/cli-root/LICENSES build/cli-root/WORK build/cli-root/TMP
cp LICENSE build/cli-root/LICENSES/FUMAN.TXT
cp LICENSES/elf2x68k-src-LICENSE.txt build/cli-root/LICENSES/SDK-BSD.TXT
cp LICENSES/COPYING.NEWLIB-4.5.0.20241231.txt build/cli-root/LICENSES/NEWLIB.TXT
cp LICENSES/GCC-13.4.0-COPYING3.txt build/cli-root/LICENSES/GCC-GPL.TXT
cp LICENSES/GCC-13.4.0-COPYING.RUNTIME.txt build/cli-root/LICENSES/GCC-RT.TXT
```

`make parts` builds components without creating or overwriting an XDF. The builder
also adds the basic Fuman/SDK notices automatically; the names above match the
Canna package so identical notices occupy only one copy.

The host tree becomes the disk root: `BIN/VIM.X` becomes `A:\BIN\VIM.X`.
Use ASCII 8.3 filenames for **every** file and directory, including documents.
Do not put SHELL.X, FUMAN.SYS or FUMANJNL.SYS in the tree: the builder supplies them.

Obtain compatible Human68k/MC68000 executables separately. For example, if your
locally prepared tool set has the following files:

```sh
cp "$HOME/fuman-tools/LS.X" build/cli-root/BIN/LS.X
cp "$HOME/fuman-tools/CAT.X" build/cli-root/BIN/CAT.X
cp "$HOME/fuman-tools/VIM.X" build/cli-root/BIN/VIM.X
```

These are **input paths to files you must provide**, not files downloaded or
provided by Fuman. Copy their required data and license documents too, following
the package's installation/redistribution terms. Fuman's MIT license does not
cover them. See [third-party boundaries](../THIRD_PARTY.md). This guide does not
supply a universal download/install script for third-party tools.

## 2. Choose whether to include Canna

For **no Canna**, skip this step and do not add a CANNA installation command.
For **Canna included**, first build its package, then copy the complete tree:

```sh
make canna-package
cp -a build/optional/canna/package/. build/cli-root/
```

Keep BIN/CANNA.X, SHARE/IME and LICENSES together. Copying CANNA.X alone is not
sufficient. Dictionary data occupies about 715 KiB. Inclusion in the image and
installation as a resident FEP are separate choices: without `--install`, the
standalone converter remains usable but shell/Vim input is not intercepted.

The tested native Vim3 executable alone is 277,386 bytes; it does not fit
alongside the complete standard Canna package in the current image. For that
combination, use the A/B recipe below instead of packing everything into cli.xdf.

<a id="startup"></a>

## 3. Set startup behavior

For the example single-drive tool disk, write:

```sh
cat > build/cli-root/AUTOEXEC.SH <<'EOF'
path A:\BIN
export VIMINIT='set kt=1 nobackup nowritebackup'
EOF
```

The VIMINIT line is for the tested native X68000 Vim3. Omit it if not using that
port. If you want **automatic Japanese console input support**, additionally run:

```sh
printf 'PROCESS=8 2 1\n' > build/cli-root/CONFIG.SYS
printf 'A:\\BIN\\CANNA.X --install\n' >> build/cli-root/AUTOEXEC.SH
```

For **Canna included but not resident**, omit those two commands. Start the
standalone converter with `A:\BIN\CANNA.X`. To install the FEP manually later,
first enable PROCESS in CONFIG.SYS and reboot, then run `A:\BIN\CANNA.X --install`.
Canna is a command/resident service; do not write `DEVICE=CANNA.X`.

The provisional primary Japanese ON/OFF key is **Ctrl+Space**. Type `nihongo`,
Space to convert, Enter to commit. In Vim use Insert mode first; turn Japanese
input off before Normal mode. Ctrl+backslash and HELP remain alternatives.
The emulator must forward Control+Space; an old MPX build may not forward Control.
See [Canna usage and limits](canna.md). Text committed by this FEP is Shift-JIS.

## 4. Generate and boot the image

```sh
python3 tools/mkxdf128.py build/boot.bin build/loader.bin build/SHELL.X build/cli.xdf --user-entry --tree build/cli-root
```

This explicit command adds the basic Fuman/SDK license notices and packages
**only** the tree you prepared; it does not
implicitly add Canna based on a previous `make`. `--file` places a file in the
root; use `--tree` for BIN and other directories. Conflicting notice contents, other duplicate names and
insufficient space are errors. Capacity errors report required and available
bytes; successful builds report remaining free bytes.
The image is a 1,261,568-byte 2HD XDF; leave space for saved files and temporary
compiler output. Never rebuild an image that is mounted or contains your only
copy of edited files. A fresh build does not preserve guest changes.

Mount `build/cli.xdf` as drive 0 and reset. Try these **guest** commands:

```text
help
path
ls -lF
cat CONFIG.SYS
vim -n -T builtin_x68k WORK/JAPAN.TXT
```

`cat CONFIG.SYS` requires CAT.X and a CONFIG.SYS file; the Vim command requires
the tested Vim port. If Canna is resident, `A:\BIN\CANNA.X --status` reports its state.
`SHELL: lookup error FFFFFFFE` means the external executable was not found:
check BIN contents, PATH, and the mounted disk. Bare ls working does not prove
that an external LS.X or other tool is installed.

## Development tools and two floppy drives

A compiler environment needs more than GCC.X: use a complete matching **guest**
compiler package, including its preprocessor/compiler stages, assembler, linker,
headers, libraries and notices. Put commands in BIN, headers in INCLUDE,
libraries in LIB, examples in WORK, and temporary files in TMP. Follow that
package's own environment settings; arbitrary compiler/library versions are not
interchangeable. GNU make and Vim must likewise be guest builds. Fuman's Ubuntu
SDK cannot be copied into BIN and executed on the MC68000.

Canna, Vim, a compiler and its libraries can exceed one floppy. In that case
keep Canna on A and prepare a separate `build/tools-root` containing BIN,
INCLUDE, LIB, WORK, TMP and the tool notices. For example, copy your complete
prearranged 8.3 tool tree with `cp -a "$HOME/fuman-tools/dev-root/." build/tools-root/`
after creating that directory. Package B using:

```sh
python3 tools/mkxdf128.py build/boot.bin build/loader.bin build/SHELL.X build/tools-b.xdf --user-entry --tree build/tools-root
```

This recipe also puts the Fuman boot files on B; B is used as the tool/data disk
while A remains drive 0. Mount both before boot. In A's AUTOEXEC.SH use:

```sh
path 'B:\BIN;A:\BIN'
export VIMINIT='set kt=1 nobackup nowritebackup'
# Add only when Canna is included and PROCESS is enabled:
A:\BIN\CANNA.X --install
```

Quote the semicolon in script mode. Build a small program in B:\WORK using the
compiler package's documented command, then run its .X output; only that proves
the installed compiler/header/library chain works. This recipe explains disk
assembly, not compatibility with every third-party tool. Distribution of tool
binaries may also require corresponding source or intact original archives.

## Canna licenses when sharing an XDF

Keep the complete Canna package notices, including `LICENSES/CANNA.TXT`
(Canna Project/NEC) and `LICENSES/PUBDIC.TXT` (dictionary terms). Original Fuman
integration is MIT; the engine, dictionaries and linked runtimes keep their own
terms. See [the license summary and originals](../LICENSES/CANNA.md).

For concrete guest GCC/make/Vim placement, startup environment and the supplied
HELLO.C/MAKEFILE example, follow [the development-tool recipe](DEVTOOLS.md).
Read [the separate tool licenses](../LICENSES/DEVTOOLS.md) before redistribution.
