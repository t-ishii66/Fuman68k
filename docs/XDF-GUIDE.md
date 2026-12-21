# Build a useful command-line XDF

[日本語](XDF-GUIDE.ja.md). Run host commands below on Ubuntu from the Fuman source
folder, after [SDK setup](BUILD.md). Guest commands run inside Fuman.

This documentation describes the current development version. Future versions may change the implementation, specifications, controls or build procedures described here.

The minimum also includes [Human68k-style commands](shell.md#human68k-style-commands).
See that guide for the exact operations, limits and remaining standard commands.

## Choose a configuration

| Build | Startup program | Included tools |
| --- | --- | --- |
| `make` | Standard SHELL.X | External LS.X, CAT.X and Vim on one A disk |
| `make WITH_CANNA=1` | Standard SHELL.X | Minimum tools on A, Canna engine on A and dictionaries on a companion B disk |
| `make PROGRAM=/path/DEMO.X OUTPUT=build/demo.xdf` | Supplied DEMO.X | Only what you add; minimum shell tools are not added automatically |
| `make image TREE=...` below | SHELL.X | Minimum tools plus your tree |

The default build downloads and builds the selected Vim port from pinned public
sources and builds Fuman's own LS.X and CAT.X. Required help, configuration and
license notices are included. There is no separate Vim disk to prepare.
`pwd`, `cd`, `echo`, `path` and `help` are shell builtins; `ls` and `cat` execute
the programs in `A:\BIN`. Installing the host cross SDK does not install guest
GCC or make; see [development tools](DEVTOOLS.md) for those additional tools.

```sh
make
```

Boot `build/fuman68k.xdf` as drive A. For Japanese input, follow the
[Canna build configurations](canna.md#build). Canna is disabled by default;
`WITH_CANNA=1` automatically also creates `build/fuman68k-ime.xdf` for drive B.
Do not swap out the dictionary disk while Japanese input is in use.

The minimum also includes `cp`, `mv`, `rm`, `mkdir` and `rmdir`. See the
[shell reference](shell.md#file-management-commands) for their syntax and limits.

## 1. Prepare optional files

The minimum tools need no staging tree. To add working files or startup settings,
use a fresh directory for each configuration:

```sh
mkdir -p build/cli-root/WORK build/cli-root/TMP
```

The tree becomes the disk root. Use ASCII 8.3 filenames for every file and
directory, including documents. Do not replace generated FUMAN.SYS,
FUMANJNL.SYS or tool files. Conflicting contents are rejected. Preserve the data,
source and license notices required by any additional applications; Fuman's MIT
license does not cover third-party tools. See [third-party boundaries](../THIRD_PARTY.md).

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

This creates a single bootable disk with SHELL, LS.X, CAT.X, Vim and your tree.
`WITH_CANNA=0` is explicit here but is also the default. Basic Fuman/SDK and Vim
notices are added automatically. Custom `PROGRAM=...` images retain their
application-only behavior. The lower-level `tools/mkxdf128.py` provides `--file`
and `--tree` for manually assembled images.
Conflicting notice contents, other duplicate names and
insufficient space are errors. Capacity errors report required and available
bytes; successful builds report remaining free bytes.
The image is a 1,261,568-byte 2HD XDF; leave space for saved files and temporary
compiler output. Never rebuild an image that is mounted or contains your only
copy of edited files. A new OUTPUT starts a fresh disk; copy your working files separately.

Mount `build/cli.xdf` as drive 0 and reset. Try these **guest** commands:

```text
help
path
ls -lF
cat AUTOEXEC.SH
vim WORK/NOTES.TXT
```

Vim selects the ordinary console configuration automatically. `i` enters Insert
mode, Esc returns to Normal mode, and `:wq` saves and exits.
`SHELL: lookup error FFFFFFFE` means an external executable was not found:
check BIN contents, PATH and the mounted disk. Both `ls` and `cat` are external
commands in the default image.

For Japanese editing on two disks, see the [Canna-plus-Vim recipe](canna.md#editing-disks).
For Canna redistribution, see [its license section](canna.md#licenses).

Guest GCC/make/Vim placement, startup environment and the supplied HELLO.C/MAKEFILE
reference configuration are described in [development tools](DEVTOOLS.md).
