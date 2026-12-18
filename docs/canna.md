# Canna conversion and experimental console FEP

[日本語](canna.ja.md)

`CANNA.X` converts romaji into Japanese using Canna's local engine and standard
Pubdic+ dictionaries. It selects candidates by clause and saves confirmed text
as Shift-JIS. It provides a standalone converter and an experimental resident
FEP for the Fuman DOS console. It does not provide a general Human68k FEP ABI
or route applications that read IOCS input directly.

Canna is **optional**. The default `make` image is one boot disk containing
SHELL and the external `LS.X`, `CAT.X` and `VIM.X`. Enabling Canna creates a pair:
A contains the programs, and a nonbootable B data disk contains the dictionaries.
Upstream Canna source is fetched at build time, rather than vendored in Git.
This describes a development version; implementation, controls and build
procedures may change.

## In this guide

| Task | Section in this file |
| --- | --- |
| Source and generated-file locations | [Integration layout](#integration) |
| Ubuntu, build variants and offline archives | [Build](#build) |
| Extra files, CONFIG.SYS and AUTOEXEC.SH | [Custom trees](#custom-tree) |
| Installation, keys, Vim and limits | [Resident FEP](#resident) |
| Standalone conversion and saved text | [Converter](#standalone) |
| Canna-plus-Vim A/B layout | [Editing disks](#editing-disks) |
| CANCHK local-engine check | [Diagnostic](#diagnostic) |
| Terms, redistribution and originals | [Licenses](#licenses) |

<a id="integration"></a>

## Integration layout

`userland/canna/` contains Fuman's original MIT-licensed integration: romaji and
Shift-JIS conversion, candidate UI, resident console FEP, target configuration
and DOS file adapters. `tools/optional/` contains the fetch, build, host
dictionary and package helpers. Upstream sources and generated outputs stay
under ignored `build/optional/canna/`; no extra checkout is required.

The complete intermediate package still contains `BIN/CANNA.X`,
`SHARE/IME/{CANNA,USER,GROUP}`, `LICENSES/`, `README.txt` and `MANIFEST.TXT`, using
8.3 names. `tools/userland_image.py` splits that package when making the standard
interactive images: the executable is `A:\BIN\CANNA.X`, and the dictionary home
is `B:\SHARE\IME`. Source, dictionary and notice paths in the intermediate
package are unchanged.

<a id="build"></a>

## Build on Ubuntu

Use the SDK and Ubuntu prerequisites in [BUILD.md](BUILD.md). Run host commands
from the Fuman source root. The default image includes the minimum external
commands and Vim, without Canna:

```sh
make
```

To add Canna, explicitly select it:

```sh
make WITH_CANNA=1 OUTPUT=build/canna.xdf
```

This produces **A: `build/canna.xdf`** and **B: `build/canna-ime.xdf`**.
Insert both before using Canna and boot A. B is a dictionary data disk, not a
second boot disk. Use writable working copies of both images. Without Canna,
`make WITH_CANNA=0 OUTPUT=build/minimal.xdf` produces only that one boot image;
it still includes LS.X, CAT.X and Vim.

| Build | A boot image | B dictionary disk | Console FEP startup |
| --- | --- | --- | --- |
| `make` | SHELL, LS.X, CAT.X, Vim | None | None |
| `make WITH_CANNA=1 OUTPUT=build/canna.xdf` | Minimum tools plus CANNA.X | `build/canna-ime.xdf` | Manual |
| `make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf` | Minimum tools plus CANNA.X | `build/fuman-fep-ime.xdf` | Automatic |
| `make PROGRAM=/path/DEMO.X OUTPUT=build/demo.xdf` | Supplied application | None by default | None |

Application-only `PROGRAM=` images are a separate low-level use of the loader;
they do not implicitly install an interactive user environment. See the
[image build guide](BUILD.md).

`WITH_FEP=1` implies Canna unless an inconsistent `WITH_CANNA=0` is supplied;
that combination is rejected. The image composer checks capacity and protects
both images against replacing guest edits when inputs change. Do not rebuild
mounted images. Keep the generated pair together; moving or renaming host image
files does not change their guest drive letters.

Canna 3.8p1 is pinned and its SHA-256 is checked before extraction. The first
Canna build needs network access and `build-essential` for host dictionary
tools; no pip packages are needed. To use an offline pinned archive:

```sh
make WITH_CANNA=1 OUTPUT=build/canna.xdf CANNA_ARCHIVE=/absolute/path/Canna38p1.tar.xz
```

To prepare only Canna components, without creating a disk image:

```sh
make canna-package
```

A fresh component-by-component build is also available:

```sh
make -C userland/canna fetch
make -C userland/canna build SDK_BIN=/absolute/path/to/m68k-xelf/bin
make -C userland/canna dictionaries
make -C userland/canna package
```

The Python entry point is `tools/optional/canna.py` with the same action names.
`fetch` and `ensure` accept `--archive /path/to/Canna38p1.tar.xz`. `ensure`
verifies/reuses complete components and rebuilds changed ones; separate component
commands preserve existing output directories. Replaced cached outputs are kept
under `build/optional/canna/previous/`.

Sources are checked against the archive before building. Dictionary creation
records a time, so independent builds need not produce identical dictionary
bytes; manifests record actual hashes. Dictionary data is about 715 KiB. The
builder reports free capacity separately for A and B.

<a id="custom-tree"></a>

## Custom trees and startup configuration

Use a fresh extra tree for each configuration and ASCII 8.3 filenames. The
builder supplies SHELL.X, FUMAN.SYS, FUMANJNL.SYS and the minimum commands; do not
add conflicting copies. Do **not** copy the entire Canna intermediate package
into A: `WITH_CANNA=1` composes the program and dictionary disks automatically.

For example, prepare a startup script and working directories on Ubuntu:

```sh
mkdir -p build/cli-root/WORK build/cli-root/TMP
cat > build/cli-root/AUTOEXEC.SH <<'EOF'
path A:\BIN
EOF
make image WITH_CANNA=1 TREE=build/cli-root OUTPUT=build/cli-canna.xdf
```

Insert `build/cli-canna.xdf` in A and `build/cli-canna-ime.xdf` in B. For the same
extra files without Canna, use `WITH_CANNA=0`; LS.X, CAT.X and Vim remain on A.
`make parts` and `make canna-package` are component-only targets, not a substitute
for composing a complete interactive image.

To install the console FEP automatically using your own startup files:

```sh
printf 'PROCESS=8 2 1\n' > build/cli-root/CONFIG.SYS
printf 'A:\\BIN\\CANNA.X --install\n' >> build/cli-root/AUTOEXEC.SH
make image WITH_CANNA=1 WITH_FEP=0 TREE=build/cli-root OUTPUT=build/cli-fep.xdf
```

Use the resulting A/B pair. Keep `WITH_FEP=0` when supplying CONFIG.SYS or
AUTOEXEC.SH yourself: the automatic `WITH_FEP=1` files would conflict. To include
Canna without resident input, omit the PROCESS setting and installation command.
The standalone converter remains available.

The dictionary home is selected by `CANNA_HOME`, or defaults to `B:\SHARE\IME`.
For a different dictionary tree, set it before starting Canna:

```sh
export CANNA_HOME='A:\CUSTOM\IME'
```

For standalone conversion, an explicit `-d` argument takes precedence over this
environment setting. The console worker inherits the setting at installation;
remove and reinstall it to change its dictionary home. Canna is a command and
resident service, not a `DEVICE=CANNA.X` driver.

<a id="resident"></a>

## Resident console FEP

Use writable copies and keep B inserted. Console FEP operation has been checked
on MC68000 with 2 MiB and 12 MiB. Vim input/saving checks concern the selected
native Vim3.0/x68.7 port, not arbitrary releases or every memory combination.
Japanese input in Vim with 2 MiB is not certified; larger documents and other
resident programs require additional free memory.

For automatic startup, build the pair with:

```sh
make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf
```

For manual installation, enable the following in `A:\CONFIG.SYS` and reboot:

```text
PROCESS=8 2 1
```

The standard image includes Vim for editing such files. You can instead prepare
reproducible startup settings through the [extra-tree procedure](#custom-tree).
Then execute from SHELL, or add the line to `A:\AUTOEXEC.SH`:

```text
A:\BIN\CANNA.X --install
```

Installation returns to SHELL while the worker stays resident.
`A:\BIN\CANNA.X --status` reports installation; omitting `--install` starts the
standalone line converter instead. No network conversion server is required.
Dictionary loading can take time on a 10 MHz machine; wait for the result.
Without PROCESS scheduling, installation is rejected before dictionary loading.

- **Ctrl+Space**: provisional primary Japanese input ON/OFF key.
  Ctrl+backslash (Ctrl+¥ on JIS) and HELP remain alternatives.
- Type romaji to compose kana. Backspace removes pending romaji or a completed
  kana. Space converts; repeated Space cycles candidates.
- With multiple clauses, Left/Right selects a clause; `[n/total]` identifies it.
- Enter commits without a newline. Press Enter again to submit the completed
  SHELL command or send a newline.
- Esc returns candidates to reading, then cancels reading. With empty preedit,
  it turns Japanese input off and passes Esc to the application.

In MPX68K, map F11 to Help under System → Key Remapping and use F11 (or Fn+F11).
HELP is reserved for FEP switching while installed and returns to normal after
removal. If MAME intercepts Ctrl+Space, disable natural keyboard and use the
emulated keyboard. Host key interception is separate from installation; use
`CANNA.X --status` to distinguish them.

For SHELL, type `echo ` with Japanese input off, enable it, type `nihongo`, press
Space and Enter, disable it, then Enter to execute. For Vim, enter Insert mode
before enabling input and turn it off before returning to Normal mode. Esc with
empty preedit can both disable input and enter Normal mode.

The bundled Vim is rebuilt from the pinned public sources. Its default settings
select Shift-JIS (`kt=1`), disable legacy FEP calls (`fc=0`) and avoid unsupported
backup names (`nobackup nowritebackup`). Use `vim FILE` directly; no separately
supplied editor binary is needed. A user-provided `VIMINIT` is preserved, so keep
these settings if replacing the defaults. See the [development-tool guide](DEVTOOLS.md)
for Vim's sources and separate license terms.

The FEP commits Shift-JIS bytes; newline format is a separate editor setting.
Switching DOS input to another foreground process resets preedit and turns input
off. Finish editing and return to SHELL before running
`A:\BIN\CANNA.X --remove`. It waits for the worker to release resident memory and
dictionary handles; unconfirmed input and unconsumed committed bytes are
discarded. The service can then be installed again without rebooting. Rejected
keys or failed conversion ring the bell while preserving the current reading.

Installation reserves 128 KiB of conversion-heap headroom before an editor can
occupy adjacent memory. Failure does not capture input. The engine uses a
512-entry dictionary cache: a verified temporary copy of `lib/RK/context.c`
changes the upstream 5120-entry setting to 512, while fetched sources stay
unchanged. Manifests record original and compiled hashes. These fixed initial
budgets do not guarantee all documents fit in 2 MiB. If an unattached CANNA-FEP
task is reported, reboot before reinstalling; the controller does not guess task
ownership or forcibly free it.

The console FEP is not a CONFIG.SYS device driver. Direct IOCS keyboard routing
and Human68k-standard KNJCTRL/FEP compatibility are not implemented, and learning
is disabled. FX-WINDOW has a separate optional local Canna backend, described
with the [editing layout](#editing-disks); installing this console service is not
how Japanese input is enabled in that desktop.

<a id="standalone"></a>

## Convert or enter text

With the Canna-enabled A/B pair inserted:

```text
A:\BIN\CANNA.X nihongo
A:\BIN\CANNA.X -o JAPAN.TXT nihongo
A:\BIN\CANNA.X -o LETTER.TXT
```

The first prints 日本語 as Shift-JIS; the second creates `JAPAN.TXT`. A romaji
argument selects the first candidate of each clause. Sentences can use continuous
romaji, such as `watashihanihonjindesu`; quote an argument containing spaces.

Without a romaji argument, the converter prompts for lines and shows clause
candidates. Type a candidate number and Enter. Enter alone selects the first
candidate on the current page; `n` and `p` change pages, and `q` cancels the line.
At the romaji prompt, `:q` or EOF ends the session. This is line-based selection,
not a live preedit area with arrow-key editing.

Output is written after all clauses are confirmed. Cancellation writes nothing;
a disk error may leave a partial new file. Output files must not already exist
and are created on the first confirmed line. Saved lines end in CRLF. Without
`-o`, confirmed text goes to stdout and prompts/candidates to stderr.

By default dictionaries are on B. For an explicit different location:

```text
A:\BIN\CANNA.X -d A:\CUSTOM\IME -o NEW.TXT
```

`-d` overrides `CANNA_HOME`, which otherwise overrides `B:\SHARE\IME`.
Romaji supports ordinary Hepburn/Kunrei spellings, contracted kana, doubled
consonants, `n`/`nn`/`n'`, small kana with `x`/`l`, and common punctuation. A reading
is limited to 255 Canna code units. Unsupported or incomplete spellings, or
candidates outside Shift-JIS, are rejected instead of silently replaced. The
standard UI and errors are English.

Learning is disabled, but Canna may open frequency files for writing and create
user/group directories during initialization: use writable dictionary-disk
copies. This command does not implement Human68k FEP control calls or the
FX-WINDOW input path. No network conversion server is required.

<a id="editing-disks"></a>

## Two disks for Canna-plus-Vim editing

The ordinary minimum image already contains `A:\BIN\LS.X`, `CAT.X` and `VIM.X`,
with Vim help, settings and notices. Canna is the optional addition:

```sh
make WITH_FEP=1 OUTPUT=build/canna-edit.xdf
cp build/canna-edit.xdf build/run-a.xdf
cp build/canna-edit-ime.xdf build/run-b.xdf
```

Insert `run-a.xdf` in drive 0 and `run-b.xdf` in drive 1 and boot A. Vim and all
commands stay on A; B holds `SHARE/IME` and its notices, and is nonbootable.
No separately supplied Vim or B-side editor tree is required. For manual FEP
installation instead of automatic startup, use `WITH_CANNA=1`, enable PROCESS in
CONFIG.SYS and install as [described above](#resident).

Run `vim JAPAN.TXT`, enter Insert mode, toggle Ctrl+Space and convert text.
Turn input off before Normal mode, then `:wq` to save and quit. Use either drive
for working files according to free space; do not remove B while Canna is active.
The complete guest GCC/make/compiler-library kit remains a separate reference
configuration with [capacity and availability limits](DEVTOOLS.md#capacity).
The supplied Vim is reproducible; that does not make the full compiler kit
reproducible, and the Ubuntu cross SDK does not execute inside Fuman.

For the graphical desktop, the default `FX_CANNA=0` image is also one boot disk
with the minimum commands and Vim. To enable its own Canna backend:

```sh
make -C userland/fx-window FX_CANNA=1 OUTPUT=../../build/fx-window-canna image
```

Insert `build/fx-window-canna/fxwin.xdf` in A and
`build/fx-window-canna/fxwin-ime.xdf` in B. The desktop uses B dictionaries without
installing the resident console service. `vim FILE` uses the desktop-aware
editor entry point; no manual `-d` option or launcher script is needed. Desktop
input remains Shift-JIS. See the [FX-WINDOW guide](fx-window.md) for its controls
and limitations.

<a id="diagnostic"></a>

## Local-engine diagnostic

`CANCHK.X` is a separate local-engine diagnostic. The standard intermediate
package stays intact; prepare the separate diagnostic package with:

```sh
python3 -B tools/optional/canna.py ensure --with-diagnostic
```

After components exist, `package --with-diagnostic` also creates
`build/optional/canna/package-diagnostic`; that component action rejects an
existing diagnostic package, while `ensure` verifies/reuses or updates it.
Add the diagnostic program to a normal Canna pair instead of replacing its
B dictionary disk:

```sh
mkdir -p build/check-root/BIN build/check-root/LICENSES
cp build/optional/canna/package-diagnostic/BIN/CANCHK.X build/check-root/BIN/
cp -a build/optional/canna/package-diagnostic/LICENSES/. build/check-root/LICENSES/
make image WITH_CANNA=1 TREE=build/check-root OUTPUT=build/canna-check.xdf
```

Boot `canna-check.xdf` in A with `canna-check-ime.xdf` in B, then run:

```text
A:\BIN\CANCHK.X B:\SHARE\IME
```

This example selects the dictionary explicitly. When omitted, CANCHK uses
`CANNA_HOME`, or `B:\SHARE\IME` if unset or empty. Success prints
`CANNA PASS local conversion`: 漢字 must be among the candidates for かんじ,
compared as exact EUC-JP code units. This is a diagnostic, not installation
of a resident FEP or external server. The minimum no-Canna image excludes CANCHK.X.

<a id="licenses"></a>

## Licenses and redistribution

Canna 3.8p1's local engine, Pubdic+ standard dictionaries and Fuman's original
integration are separate works. CANNA.X is not covered solely by Fuman's MIT
license.

| Component | Copyright holders and terms | Original notices inside the package/XDF |
| --- | --- | --- |
| Canna local engine | Canna Project and NEC Corporation permission clauses | `LICENSES/CANNA.TXT` |
| Pubdic+ standard dictionaries | Pubdic+ Project's separate permission terms | `LICENSES/PUBDIC.TXT` |
| Fuman's original integration and FEP | Fuman68k MIT license | `LICENSES/FUMAN.TXT` |
| Linked SDK runtimes | Separate elf2x68k, Newlib and GCC runtime terms | Corresponding files in `LICENSES/` |

The Canna clauses permit use, copying, modification, distribution and sale
subject to retaining copyright and permission notices, including them in
supporting documentation, and restrictions on using the authors', contributors'
and NEC's names in advertising without prior written permission. Preserve the
warranty/liability disclaimers and read both the Canna Project and NEC clauses.
Use of Canna, NEC or contributor names does not imply their endorsement.

Pubdic+ permits use, copying, modification and distribution for any purpose
under its own permission and warranty/liability disclaimer text. Retain that
text rather than replacing it with a generic MIT template. Its Japanese notice
takes precedence if the Japanese and English versions differ.

The Canna package build obtains original upstream notices under
`build/optional/canna/package/LICENSES/`. The image composer places the engine
on A and dictionaries on B, retaining the applicable notices on both media;
package README and manifest files accompany the dictionary disk. Keep those
notices and provenance materials with a redistributed disk pair or package.
The complete package does not have to occupy one XDF, but distributing only
CANNA.X or dictionary files without their required notices is insufficient.
This also applies to custom images. Local fetching and building do not remove
redistribution obligations. Vim and the other minimum tools have their own
[license and source guidance](DEVTOOLS.md#licenses).

The adopted engine, dictionaries and original integration are built by this
recipe; the GPL canuum frontend and zipcode-generation tools are not built.
Additional or modified Canna components and dictionaries require checking their
own terms. A no-Canna configuration still has Fuman and SDK runtime terms.

Original terms and source references:

- [Canna 3.8p1 release](https://github.com/canna-input/canna/releases/tag/release-3.8p1)
- [Canna Project and NEC clauses](https://github.com/canna-input/canna/blob/release-3.8p1/COPYRIGHT)
- [Pubdic+ original notices](https://github.com/canna-input/canna/blob/release-3.8p1/dic/ideo/pubdic/COPYRIGHT)
- [Fuman MIT license](../LICENSE)
- [SDK runtime notices](../LICENSES/index.md)

`CANNA.TXT` and `PUBDIC.TXT` above are files inside the generated package/XDF,
not files committed to this repository. Upstream sources and notices are
obtained at build time. This section identifies the adopted components;
the complete original notices govern, rather than this summary.
