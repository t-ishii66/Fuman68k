# Build a useful command-line XDF

[日本語](XDF-GUIDE.ja.md). Run host commands below on Ubuntu from the Fuman source
folder, after [SDK setup](BUILD.md). Guest commands run inside Fuman.

This documentation describes the current development version. Future versions may change the implementation, specifications, controls or build procedures described here.

## Choose a configuration

| Build | Startup program | External commands |
| --- | --- | --- |
| `make` | Standard SHELL.X | Builtins are available; external tools are supplied separately |
| `make PROGRAM=/path/DEMO.X OUTPUT=build/demo.xdf` | Supplied DEMO.X | Only what you add |
| `make image TREE=...` below | SHELL.X | Files placed in the tree |

For standard Japanese-input and no-Canna variants, see the [Canna build configurations](canna.md#build).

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
also adds the basic Fuman/SDK notices automatically; using the reserved names
above keeps identical basic notices in one copy.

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

For Japanese input, follow the [Canna custom-tree configuration](canna.md#custom-tree).

<a id="startup"></a>

## 2. Set startup behavior

For a general PATH and startup message, write:

```sh
cat > build/cli-root/AUTOEXEC.SH <<'EOF'
path A:\BIN
echo Fuman68k is ready
EOF
```

Interactive SHELL executes this file before its first prompt; see the
[shell reference](shell.md) for syntax. Japanese-input startup and Vim settings
are kept in the [Canna guide](canna.md#custom-tree).

## 3. Generate and boot the image

```sh
make image WITH_CANNA=0 TREE=build/cli-root OUTPUT=build/cli.xdf
```

This example selects `WITH_CANNA=0`, adding basic Fuman/SDK notices and
**only** the prepared tree. Applications are included only if supplied in TREE,
not implicitly from a previous build. The lower-level `tools/mkxdf128.py`
also provides `--file` for root files and `--tree` for directories.
Conflicting notice contents, other duplicate names and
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
cat AUTOEXEC.SH
vim -n -T builtin_x68k WORK/NOTES.TXT
```

`cat AUTOEXEC.SH` requires CAT.X; the Vim command requires the tested Vim port.
`SHELL: lookup error FFFFFFFE` means the external executable was not found:
check BIN contents, PATH, and the mounted disk. Bare ls working does not prove
that an external LS.X or other tool is installed.

For Japanese editing on two disks, see the [Canna-plus-Vim recipe](canna.md#editing-disks).
For Canna redistribution, see [its license section](canna.md#licenses).

Guest GCC/make/Vim placement, startup environment and the supplied HELLO.C/MAKEFILE
reference configuration are described in [development tools](DEVTOOLS.md).
