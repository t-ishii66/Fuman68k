# Canna conversion and experimental console FEP

[日本語](canna.ja.md)

`CANNA.X` converts romaji into Japanese using Canna's local engine and standard
Pubdic+ dictionaries. It can select candidates by clause and save confirmed text
as Shift-JIS. It provides a standalone converter and an experimental resident
FEP for the Fuman DOS console. This does not provide a general Human68k FEP ABI
or support applications that read IOCS input directly.

The standard Fuman boot image includes `BIN/CANNA.X`, dictionaries and notices.
Canna upstream source is downloaded at build time; it is not vendored in Git.
This documents the current development version; implementation, controls and
build procedures may change in future versions.

## In this guide

| Task | Section in this file |
| --- | --- |
| Source and generated-file locations | [Integration layout](#integration) |
| Ubuntu, build variants and offline archives | [Build](#build) |
| Package files, CONFIG.SYS and AUTOEXEC.SH | [Custom trees](#custom-tree) |
| Installation, keys, Vim and limits | [Resident FEP](#resident) |
| Standalone conversion and saved text | [Converter](#standalone) |
| Canna-plus-Vim A/B layout | [Editing disks](#editing-disks) |
| CANCHK and a diagnostic B disk | [Diagnostic](#diagnostic) |
| Terms, redistribution and originals | [Licenses](#licenses) |

<a id="integration"></a>

## Integration layout

`userland/canna/` is the source and component-build entry point for Fuman's
original MIT-licensed integration: romaji and Shift-JIS conversion, candidate
UI, resident console FEP, target configuration and DOS file adapters.
`tools/optional/` contains the fetch, build, host dictionary and packaging
helpers. Upstream sources, generated dictionaries and executables stay under
ignored `build/optional/canna/`; no additional Canna checkout is required.

<a id="build"></a>

## Build on Ubuntu

Use the SDK and Ubuntu environment described in [BUILD.md](BUILD.md).
Run host commands from the Fuman source root unless another working directory
is stated. The standard `make` build automatically prepares the pinned Canna
components.
The Ubuntu prerequisites include `build-essential` for host dictionary tools.

For a fresh component-by-component build, run:

```sh
make -C userland/canna fetch
make -C userland/canna build SDK_BIN=/absolute/path/to/m68k-xelf/bin
make -C userland/canna dictionaries
make -C userland/canna package
```

The equivalent Python helper is `tools/optional/canna.py` with those same action
names. `ensure` verifies/reuses complete components and rebuilds changed ones.

The fetch action pins Canna 3.8p1 and verifies SHA-256 before extraction.
`fetch` and `ensure` accept `--archive /path/to/Canna38p1.tar.xz` for the
pinned archive offline. From make, use
`make canna-package CANNA_ARCHIVE=/absolute/path/Canna38p1.tar.xz`.
Source files are checked against the archive before building. Component-specific
commands preserve existing output directories; move them aside before repeating
those commands, or use `ensure`. Standard builds retain replaced outputs under
`build/optional/canna/previous/`.

The dictionary generator records a creation time, so separate builds need not
produce identical dictionary bytes. Manifests record actual hashes.
The generated package includes `BIN/CANNA.X`, `SHARE/IME/{CANNA,USER,GROUP}`,
`LICENSES/`, `README.txt` and `MANIFEST.TXT`, using 8.3 filenames.
With the current kernel and shell it fits one 1,261,568-byte XDF; the standard
image builder prints the remaining free bytes. About 715 KiB is dictionary data;
resident-service code changes the remaining capacity.

The standard build produces the MC68000 command and host-generated dictionaries.
Network access is needed for the initial Canna download; no additional Python
packages from pip are required. Verified outputs are reused on subsequent builds.

To build a smaller interactive image without Canna, or opt into Canna for a
custom application image, use the following. Custom `PROGRAM=` images omit
Canna by default; `WITH_CANNA=1` adds it only if the complete tree fits.

```sh
make WITH_CANNA=0 OUTPUT=build/minimal.xdf
make PROGRAM=/absolute/path/DEMO.X WITH_CANNA=1 OUTPUT=build/demo-canna.xdf
```

`make canna-package` prepares only the Canna package, without creating an XDF.

| Build | Startup program | Canna and dictionaries | Other tools |
| --- | --- | --- | --- |
| `make` | SHELL.X | Included; FEP is not automatically installed | Not included |
| `make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf` | SHELL.X | Included with resident startup | Not included |
| `make WITH_CANNA=0 OUTPUT=build/minimal.xdf` | SHELL.X | Not included | Not included |
| `make PROGRAM=/path/DEMO.X OUTPUT=build/demo.xdf` | Supplied DEMO.X | Not included by default | Only what you supply |
| Custom tree below | SHELL.X | Copied into TREE or selected by `WITH_CANNA=1` | Only what you supply |

<a id="custom-tree"></a>

## Custom trees and startup configuration

Use this host-side procedure when choosing whether to include Canna and whether
to install its resident FEP. Start with a fresh tree for each configuration,
use ASCII 8.3 names throughout, and do not put SHELL.X, FUMAN.SYS or FUMANJNL.SYS
in the tree: the builder supplies them.

```sh
make parts
mkdir -p build/cli-root/BIN build/cli-root/LICENSES build/cli-root/WORK build/cli-root/TMP
```

For **Canna included**, build and copy the complete package:

```sh
make canna-package
cp -a build/optional/canna/package/. build/cli-root/
```

Keep BIN/CANNA.X, SHARE/IME and LICENSES together; CANNA.X alone is insufficient.
Required notices with the same names and contents as the builder's automatic
notices are kept once. Dictionary data occupies about 715 KiB. For **no Canna**,
skip the package build/copy and do not add the PROCESS setting or installation
command below.

Set the initial PATH with AUTOEXEC.SH:

```sh
cat > build/cli-root/AUTOEXEC.SH <<'EOF'
path A:\BIN
EOF
```

For **automatic Japanese console input**, additionally run:

```sh
printf 'PROCESS=8 2 1\n' > build/cli-root/CONFIG.SYS
printf 'A:\\BIN\\CANNA.X --install\n' >> build/cli-root/AUTOEXEC.SH
```

Use `WITH_FEP=0` when supplying your own CONFIG.SYS or AUTOEXEC.SH in the tree;
combining those files with `WITH_FEP=1` is a conflict error. For **Canna included
but not resident**, omit the PROCESS setting and installation command. The
standalone converter remains usable but shell/Vim input is not intercepted.
To install manually later, reboot an image with PROCESS enabled in CONFIG.SYS,
then run `A:\BIN\CANNA.X --install`. Canna is a command/resident service,
not a `DEVICE=CANNA.X` driver.

```sh
make image WITH_CANNA=0 TREE=build/cli-root OUTPUT=build/cli.xdf
```

Canna was copied into this tree explicitly, so `WITH_CANNA=0` prevents another
implicit addition. Alternatively, use `WITH_CANNA=1` to add the standard package
to the same TREE without copying it manually. Identical files are deduplicated;
conflicting contents are rejected. The builder checks capacity before replacing
an output. Leave room for edits/temporary files and do not rebuild mounted media.

The tested native Vim3 executable alone is 277,386 bytes and does not fit beside
the complete standard Canna package in one XDF. Use the
[two-disk editing recipe](#editing-disks) instead. Vim3's VIMINIT settings,
input controls and character encoding are described in the following section.

<a id="resident"></a>

## Resident console FEP

Use writable disk copies. Console FEP operation has been tested on MC68000 with
2 MiB and 12 MiB. Selected native Vim3 input/saving checks target the 277,386-byte
build, not arbitrary Vim releases. These are separate checks, not every
application/memory combination: Japanese input in Vim with 2 MiB has not been
validated for this version. Larger editing sessions and other resident programs
require additional free memory.

To build the standard Canna image with automatic resident startup:

```sh
make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf
```

For custom startup settings, the standard disk has no editor or shell redirection
for creating startup files.
Prepare a [startup-configured image on Ubuntu](#custom-tree), with the
following background setting in `A:\CONFIG.SYS`, then reboot:

```text
PROCESS=8 2 1
```

Then run the following from SHELL, or add it as a line in `A:\AUTOEXEC.SH`:

```text
A:\BIN\CANNA.X --install
```

The installer returns to SHELL while the worker remains resident. Check it with
`A:\BIN\CANNA.X --status`. The install line does not open the standalone
line-based converter or wait for `:q`. Omitting `--install` retains that converter.
The worker uses local dictionaries; no network server is needed. Installation
reports dictionary loading before it is ready; on a 10 MHz machine with limited
RAM this can take time. Wait for the installation result before entering commands.
If PROCESS scheduling is unavailable, installation is rejected before dictionary
loading instead of waiting for initialization to fail.

- **Ctrl+Space**: provisional primary Japanese input ON/OFF key.
  Ctrl+backslash (Ctrl+¥ on JIS) and HELP remain alternatives.

- Type romaji to compose kana. Backspace removes pending romaji or one completed
  kana character. Space converts; repeated Space cycles candidates.
- With multiple clauses, Left/Right selects a clause; the row prefix `[n/total]`
  identifies which clause Space will change.
- Enter commits the selected text without a newline. Press Enter again to send
  a newline or execute the completed SHELL command.
- Esc returns candidates to reading, then cancels reading. With empty preedit,
  it turns Japanese input off and passes Esc to the application.

HELP also toggles the resident console FEP. In MPX68K, set System → Key
Remapping → F11 → Help and press F11 (Fn+F11 on keyboards with media keys).
While the FEP is installed, HELP is reserved for this purpose. This provides a
toggle on hosts that do not forward Control. After removal, HELP has its normal
function-key behavior.

If MAME does not forward Ctrl+Space, disable its natural-keyboard mode and use
the emulated keyboard. Host/emulator key interception is separate from FEP
installation; `A:\BIN\CANNA.X --status` checks whether the service is installed.

For SHELL, type `echo ` with Japanese input off, enable it, type `nihongo`, press
Space and Enter, disable it, then press Enter to execute. For Vim, first enter
Insert mode and then enable Japanese input. Turn it off before returning to
Normal mode, or press Esc with empty preedit to switch off and enter Normal.
For the current X68000 Vim3 port, execute `:set kt=1` before entering Japanese:
its initial encoding option and character table need explicit synchronization.
Set `nobackup nowritebackup` on 8.3 filesystems to avoid unsupported backup names.
To apply these settings automatically, add this optional line to `AUTOEXEC.SH`:

```sh
export VIMINIT='set kt=1 nobackup nowritebackup'
```

The FEP commits Shift-JIS bytes. Vim's newline format is a separate editor option.
Switching DOS input to another foreground process resets preedit and turns Japanese input off. Run `A:\BIN\CANNA.X --remove` from SHELL to stop the worker and release its
resident memory and dictionary handles. Pending, unconfirmed input is discarded;
finish editing and return to SHELL before removing it. Unconsumed committed
bytes are also discarded. A rejected key or failed conversion rings the bell
and leaves the current reading available for correction. `--remove` waits for the
worker to exit; the service can then be installed again without rebooting.

The worker reserves 128 KiB of conversion heap headroom during installation,
before an editor can occupy the adjacent memory region. Installation fails
without capturing input if that reservation or dictionary initialization fails.
The engine uses a bounded 512-entry dictionary cache. The build changes the
upstream 5120-entry setting to 512 in a verified temporary copy of
`lib/RK/context.c`; fetched sources stay unchanged. The manifest records both
original and compiled source hashes. These are fixed initial
budgets, not a guarantee that every document or conversion fits in 2 MiB.
If an unattached `CANNA-FEP` task is reported, reboot before reinstalling; the
controller does not guess the ownership of a same-named task or forcibly free it.

This is a DOS-console integration, not a CONFIG.SYS device driver. Direct IOCS
keyboard routing, Human68k-standard KNJCTRL/FEP compatibility and FX-WINDOW
integration are not implemented. Learning is disabled. Keep the standalone
converter available for applications outside the supported console path.

<a id="standalone"></a>

## Convert or enter text

With the package installed on drive A:

```text
A:\BIN\CANNA.X nihongo
A:\BIN\CANNA.X -o JAPAN.TXT nihongo
A:\BIN\CANNA.X -o LETTER.TXT
```

The first command prints 日本語 as Shift-JIS. The second creates `JAPAN.TXT`.
With a romaji argument, the first candidate of each clause is selected.
For a sentence, use continuous romaji, for example `watashihanihonjindesu`.
A single quoted argument can include spaces.

Without a romaji argument, the command prompts for lines of romaji and displays
candidates for each clause. Type a candidate's absolute number and press Enter.
Enter alone selects the first candidate on the displayed page; `n` and `p` move
between pages. `q` cancels the current line. At the romaji prompt, `:q` or EOF
ends the session. Candidate selection is line-based, rather than a live preedit
area with arrow-key editing.

A line is sent to output after all its clauses are confirmed; cancelling it
writes nothing. A disk write failure can still leave a partial new file.
Output files must not already exist; they are created on the first confirmed line. Each saved line ends with CRLF.
Without `-o`, confirmed text goes to stdout; prompts and candidates go to stderr.
For dictionaries on another drive, supply their home:

```text
A:\BIN\CANNA.X -d B:\SHARE\IME -o NEW.TXT
```

Romaji supports ordinary Hepburn/Kunrei spellings, contracted kana, doubled
consonants, `n`/`nn`/`n'`, small kana with `x`/`l`, and common punctuation.
Unsupported or incomplete spellings are rejected. A reading is limited to 255
Canna code units. Candidates outside the supported Shift-JIS representation are
rejected rather than silently replaced. The standard UI and errors are English.

Learning is disabled. Canna may open frequency files for writing and creates
user/group directories during initialization, so use writable copies.
The command does not implement Human68k FEP control calls or FX-WINDOW integration.
No network conversion server is required.

<a id="editing-disks"></a>

## Two disks for Canna-plus-Vim editing

This A/B layout is for **editing**: Canna and dictionaries on A, Vim and
optionally LS.X/CAT.X on B. It does not place the DEVTOOLS compiler, headers
and libraries on B: that full set exceeds B's capacity, and Canna leaves too
little space on A to split it. For C development, see the
[no-Canna reference layout and its capacity limits](DEVTOOLS.md).
The Ubuntu cross SDK cannot execute inside Fuman.

For example, put a separately supplied compatible Vim and its notices in a
fresh editing tree. Include original notices for LS.X/CAT.X too if adding them.

```sh
mkdir -p build/editor-root/BIN build/editor-root/WORK build/editor-root/LICENSES
cp "$HOME/fuman-tools/VIM.X" build/editor-root/BIN/VIM.X
cp -a "$HOME/fuman-tools/vim-notices/." build/editor-root/LICENSES/
make image WITH_CANNA=0 TREE=build/editor-root OUTPUT=build/editor-b.xdf
```

`vim-notices` is your separately supplied set of Vim/linked-runtime notices,
not a directory distributed by Fuman. The builder automatically adds the basic
Fuman/selected-SDK notices as well. B also contains boot files, but insert A as
drive 0 and B as drive 1 and boot A. Use this AUTOEXEC.SH on A, with Canna
included as in the custom-tree procedure above. Update its startup files and
build the A image:

```sh
cat > build/cli-root/AUTOEXEC.SH <<'EOF'
path 'B:\BIN;A:\BIN'
export VIMINIT='set kt=1 nobackup nowritebackup'
A:\BIN\CANNA.X --install
EOF
printf 'PROCESS=8 2 1\n' > build/cli-root/CONFIG.SYS
make image WITH_CANNA=0 TREE=build/cli-root OUTPUT=build/canna-edit-a.xdf
```

Quote the semicolon in script mode. In Fuman, use
`vim -n -T builtin_x68k B:\WORK\JAPAN.TXT` to check Japanese input and saving.
This recipe does not certify arbitrary Vim versions or capacity for extra tools.

<a id="diagnostic"></a>

## Local-engine diagnostic

`CANCHK.X` is a separate local-engine diagnostic. Keep the standard
`build/optional/canna/package` intact and create the separate
`build/optional/canna/package-diagnostic` with:

```sh
python3 tools/optional/canna.py ensure --with-diagnostic
```

The standard package does not need moving aside or overwriting. After preparing
components, `package --with-diagnostic` also creates the diagnostic package;
that component-specific action rejects an existing diagnostic package, so use
`ensure` to verify/reuse or update it. The complete diagnostic package does not
fit beside Canna, dictionaries and SHELL on A. Put only CANCHK and its notices
on a separate B image:

```sh
make parts
mkdir -p build/check-root/BIN build/check-root/LICENSES
cp build/optional/canna/package-diagnostic/BIN/CANCHK.X build/check-root/BIN/
cp -a build/optional/canna/package-diagnostic/LICENSES/. build/check-root/LICENSES/
make image WITH_CANNA=0 TREE=build/check-root OUTPUT=build/check-b.xdf
```

Insert the ordinary Canna image in drive 0 and `check-b.xdf` in drive 1,
boot A, then run:

```text
B:\BIN\CANCHK.X A:\SHARE\IME
```

Success prints `CANNA PASS local conversion`. It verifies that 漢字 is among the
candidates for かんじ using exact EUC-JP code units.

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

The standard build obtains original upstream notices and copies them into
`build/optional/canna/package/LICENSES/` and the generated XDF. When distributing
Canna-enabled XDFs or packages, keep the complete package, including LICENSES,
README and MANIFEST; do not extract and distribute only CANNA.X and dictionaries.
This applies to custom tool images as well. Downloading and building locally
does not remove redistribution obligations.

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
