# Build Fuman68k on Ubuntu

The supported build environment is **Ubuntu 24.04 LTS, x86_64 (amd64)**.
[日本語の手順](BUILD.ja.md)

This guide covers Ubuntu only. Other operating systems and CPU architectures
are outside the build instructions for this version.
Docker, x68k-devel, Human68k system files and ROMs are not build prerequisites.
The SDK is downloaded separately from its official GitHub release.

## 1. Install host prerequisites

On Ubuntu, install these packages with an administrator account:

```sh
sudo apt-get update
sudo apt-get install -y git make build-essential python3 tar bzip2 wget ca-certificates patch libarchive-dev libgmp10 libmpfr6 libmpc3 libzstd1 zlib1g
```

Python 3.10 or later is required. No Python packages from pip are needed.

## 2. Download and install the SDK locally

This installs the SDK in your own directory, without system-wide changes.
Use the pinned version below rather than an arbitrary newer SDK.

```sh
mkdir -p "$HOME/fuman-build"
cd "$HOME/fuman-build"
wget -O elf2x68k-Linux-20260602.tar.bz2 https://github.com/yunkya2/elf2x68k/releases/download/20260602/elf2x68k-Linux-20260602.tar.bz2
printf '%s  %s\n' 625968297d140b5b5a47edbc67d69a0b505b0891adb152b45adeee5329fd9832 elf2x68k-Linux-20260602.tar.bz2 | sha256sum -c -
tar -xjf elf2x68k-Linux-20260602.tar.bz2
export PATH="$PWD/m68k-xelf/bin:$PATH"
m68k-xelf-gcc --version
```

Continue only if the checksum reports `OK`. The compiler should report GCC 13.4.0.
The archive includes the Newlib runtime required for Fuman's SHELL;
`install-xclib.sh` is not needed for this build.
Retain the SDK's license notices. See [third-party terms](../THIRD_PARTY.md).

The PATH setting applies to this terminal session. In a new session, run:

```sh
export PATH="$HOME/fuman-build/m68k-xelf/bin:$PATH"
```

## 3. Obtain Fuman68k and build

```sh
cd "$HOME/fuman-build"
git clone https://github.com/t-ishii66/Fuman68k.git
cd Fuman68k
make
ls -l build/fuman68k.xdf
```

A GitHub source archive also works: extract it and run `make` next to its Makefile.
The minimum/default result is **one bootable XDF**, `build/fuman68k.xdf`
(1,261,568 bytes), with Fuman, SHELL and real external commands:

| Location | Purpose |
| --- | --- |
| `BIN/LS.X` | File and directory listings, including `ls BIN` |
| `BIN/CAT.X` | Display or concatenate files |
| `BIN/VIM.X`, `BIN/VIM.HLP` | Editing and Vim help |
| `BIN/CP.X`, `BIN/MV.X`, `BIN/RM.X` | Copy, rename/move and delete files |
| `BIN/MKDIR.X`, `BIN/RMDIR.X` | Create and remove directories |
| `BIN/COPY.X`, `BIN/DEL.X`, `BIN/DIR.X`, `BIN/TYPE.X` | Human-style copy, delete, list and display commands |
| Other Human68k-style external tools | [Command list, supported operations and limits](shell.md#human68k-style-commands) |
| `BIN/SHELL.X` | Script execution from any working directory |

Vim 3.0/x68.7 is rebuilt with the SDK from pinned public source archives,
automatically downloaded and checksum-verified. No separately prepared guest
kit is needed. Its original notices and linked-runtime notices are included.
**Canna is not included in the minimum configuration.**

Mount the XDF in floppy drive 0 and boot using appropriately supplied firmware.
No emulator or firmware is needed to build it. Try these guest commands:

```text
ls BIN
ls -lF BIN
cat LICENSES/FUMAN.TXT
COPY LICENSES/FUMAN.TXT NOTICE.TXT
TYPE NOTICE.TXT
DEL NOTICE.TXT
vim NOTES.TXT
```

In Vim, `i` enters Insert mode, Esc returns to Normal mode, and `:wq` followed by
Enter saves and quits. Files default to Shift-JIS. Use writable disposable image
copies. A successful build does not certify all Human68k applications.

For the separate experimental HDD boot image, see the [native SCSI HDD guide](storage.md#native-scsi-hdd-boot-experimental). Normal `make` remains the one-XDF minimum configuration.

## Optional: Canna Japanese input

```sh
make WITH_CANNA=1 OUTPUT=build/canna.xdf
```

Insert `build/canna.xdf` in drive 0 (**A**) and the automatically generated
`build/canna-ime.xdf` in drive 1 (**B**). A still contains LS, CAT and Vim, plus
CANNA.X; B contains the dictionaries and is a data disk, not a second boot disk.
For CONFIG.SYS, automatic resident startup and Ctrl+Space controls, see the
[Canna guide](canna.md). This is optional; minimum editing needs only A.

## Optional: host tests

Clang is optional for building images. To run host tests:

```sh
sudo apt-get install -y clang libclang-rt-dev
make test HOST_CC=clang
```

## Optional: package your own application

```sh
make PROGRAM=/absolute/path/DEMO.X OUTPUT=/absolute/path/demo.xdf
```

The application must be an MC68000 Human68k HU executable with an ASCII 8.3 name.
This application-only image does not automatically add the interactive tools or
Canna. [License boundaries](../THIRD_PARTY.md) still apply.

## Build parts and preserve existing images

`make parts` builds boot.bin, loader.bin and SHELL.X without creating a disk.
`make base-tools-package` builds the 27 original base-command executables; `make vim-package` builds Vim.
Normal `make` preserves existing image bytes, including guest edits, when inputs
are unchanged. When inputs change, pristine generated images can be rebuilt;
modified images are rejected before replacement. Canna pairs preflight both A
and B before installing either candidate. Back up your edits and use a fresh
`OUTPUT`, or explicitly request `REPLACE_MODIFIED_IMAGE=1`.

Different options still use the same default output name. Keep separate
configurations with separate OUTPUT paths. Direct `tools/mkxdf128.py` execution
is a lower-level explicit replacement operation.

`make clean` removes kernel/SHELL objects and executables while retaining XDFs
and component caches. `make distclean` also removes `build/optional` and
`build/*.xdf` with their input records, including guest edits. XDFs in deeper
subdirectories and outside `build/` remain. `TOOL` is an optional execution prefix; it is empty for a native build.

## Custom trees

Use fresh staging directories. For example:

```sh
mkdir -p build/my-root/WORK build/my-root/TMP
printf 'Example text\r\n' > build/my-root/WORK/HELLO.TXT
make image TREE=build/my-root OUTPUT=build/custom.xdf
```

This adds files **alongside** the mandatory LS/CAT/Vim package, rather than
replacing the minimum tools. Use ASCII 8.3 names for staged files/directories.
Conflicting contents, reserved names, missing notices and capacity errors stop
the build. Required Fuman, Vim and SDK notices are included automatically.
See the [XDF guide](XDF-GUIDE.md) for additional programs and startup scripts.
GCC and guest make are separate: see the [C development reference](DEVTOOLS.md)
for its availability and capacity limits. The Ubuntu cross compiler is not a
guest executable.

## Offline Vim inputs

Obtain the exact archives recorded by `tools/optional/vim.py`, then use:

```sh
make VIM_ARCHIVE=/absolute/path/vim-3.0.tar.gz VIM_PORT_ARCHIVE=/absolute/path/vim3x687.lzh
```

Hashes are checked before extraction. Corresponding prepared sources and build
metadata are retained beside the package under `build/optional/vim/`.
Original Vim notices govern Vim; Fuman's MIT license does not replace them.

## Troubleshooting

- Compiler missing: set the SDK PATH in the same terminal.
- Exec format error: the supported SDK requires x86_64 Linux.
- Missing shared libraries: install all prerequisites, including libarchive.
- Network failure: use the pinned offline archives; do not substitute unknown versions.

See the [SDK project](https://github.com/yunkya2/elf2x68k) for SDK information.
