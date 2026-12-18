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
sudo apt-get install -y git make build-essential python3 tar bzip2 wget ca-certificates libgmp10 libmpfr6 libmpc3 libzstd1 zlib1g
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

If you downloaded a GitHub source archive instead, extract it and run `make`
in the directory containing its Makefile.

The output is `build/fuman68k.xdf` (1,261,568 bytes), containing Fuman68k, SHELL,
`BIN/CANNA.X`, standard Canna dictionaries and license notices. The standard
build fetches pinned Canna 3.8p1 source and checks its SHA-256 before building
the MC68000 command and host-generated dictionaries. Network access is needed
for the initial Canna download. No Python packages from pip are required.
No emulator or firmware is needed to produce it. To boot it, mount the XDF as
floppy drive 0 in an X68000 emulator; obtain any required firmware separately
under its own terms. Building an image does not establish application compatibility.

## Optional: host tests

The XDF build above does not require Clang. To run the included host tests:

```sh
sudo apt-get install -y clang libclang-rt-dev
make test HOST_CC=clang
```

## Optional: package your own application

From the Fuman68k source directory:

```sh
make PROGRAM=/absolute/path/DEMO.X OUTPUT=/absolute/path/demo.xdf
```

The application must be an MC68000-compatible Human68k HU-format executable
with an ASCII 8.3 filename. The generated disk contains the current Fuman kernel
and that executable. See [license boundaries](../THIRD_PARTY.md).

`make clean` removes local objects, binaries and host-test executables. It keeps
XDFs and optional downloaded/built components. `make distclean` additionally
removes `build/optional/`, `build/*.xdf` and their build records, including any
guest edits in those images. Neither target removes an externally specified OUTPUT.
`TOOL` is an optional execution prefix and defaults to empty.

## Canna integration

The standard interactive image includes Canna. Its upstream source and generated
files stay in ignored `build/optional/canna/`; they are not vendored in Git.
Verified outputs are reused on subsequent builds. Superseded component builds
are retained under `build/optional/canna/previous/`. See the [Canna guide](canna.md)
for component builds and [README](../README.md) for use.

`make WITH_CANNA=0 OUTPUT=build/minimal.xdf` builds a separate smaller interactive
image. Custom `PROGRAM=` images
omit Canna by default; `WITH_CANNA=1` includes it if the complete tree fits.
The packager checks capacity before replacing an existing output image.

## Troubleshooting

- `m68k-xelf-gcc: not found`: set PATH as shown above in the same terminal.
- `Exec format error`: check `uname -m`; this SDK requires x86_64 Linux.
- Missing shared libraries: install the prerequisite packages above.

For SDK information, see the [upstream project](https://github.com/yunkya2/elf2x68k).

## Add commands, Vim or a development environment

Follow [the tool-disk guide](XDF-GUIDE.md) for BIN/INCLUDE/LIB layout,
Canna inclusion versus resident installation, no-Canna builds, and A/B recipes.
A plain build does not include external LS.X, CAT.X, VIM.X, GCC or make.

For concrete guest GCC/make/Vim placement, startup environment and the supplied
HELLO.C/MAKEFILE example, follow [the development-tool recipe](DEVTOOLS.md).
Read [the separate tool licenses](../LICENSES/DEVTOOLS.md) before redistribution.

## Build parts and preserve existing images

`make parts` builds only boot.bin, loader.bin and SHELL.X without updating an XDF.
`make canna-package` prepares only the Canna package.
Ordinary `make` reuses an existing XDF when its inputs and settings are unchanged,
preserving guest edits. When inputs changed and the existing image was also
modified in the guest, replacement is refused. Choose another `OUTPUT`, or back
up your edits before explicitly rebuilding with `REPLACE_MODIFIED_IMAGE=1`.
Direct execution of `tools/mkxdf128.py` is an explicit image-generation operation
and replaces an existing output.

Generated images automatically include Fuman's MIT notice and the selected SDK's
basic notices. Check the terms of additional applications and libraries and add
their required documents to the input tree separately.

## FEP startup and custom trees

`make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf` adds CONFIG.SYS with PROCESS and
AUTOEXEC.SH that installs Canna to the standard SHELL/Canna disk. For custom
startup files use `WITH_FEP=0` and place them in your tree. Combining
`WITH_FEP=1` with CONFIG.SYS or AUTOEXEC.SH in the tree is a conflict error.

`make image WITH_CANNA=0 TREE=build/my-root OUTPUT=build/custom.xdf` builds
components and packages that tree plus basic notices. Use `WITH_CANNA=1` to
add the standard Canna package if it was not copied manually. Identical files
are deduplicated; conflicting contents are rejected. To supply the offline
archive, add `CANNA_ARCHIVE=/absolute/path/Canna38p1.tar.xz`.
