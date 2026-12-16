# Optional Canna Japanese conversion command

`CANNA.X` converts romaji into Japanese using Canna's local engine and standard
Pubdic+ dictionaries. It can select candidates by clause and save confirmed text
as Shift-JIS. This is a **standalone command**, not a system-wide FEP: it does
not intercept input to SHELL, Vim or other applications.

Canna source, dictionaries and executables are downloaded/generated separately.
They are not bundled in this repository or the normal Fuman boot image.

## Build on Ubuntu

Use the SDK and Ubuntu environment described in [BUILD.md](BUILD.md).
The host dictionary tools additionally require `build-essential`:

```sh
sudo apt-get install -y build-essential
python3 tools/optional/canna.py fetch
python3 tools/optional/canna.py build --sdk-bin /absolute/path/to/m68k-xelf/bin
python3 tools/optional/canna.py dictionaries
python3 tools/optional/canna.py package
```

The integration directory is `userland/canna/`. It also provides `make fetch`,
`make build SDK_BIN=/absolute/path/to/m68k-xelf/bin`, `make dictionaries` and
`make package` as entry points for those same operations.

The fetch command pins Canna 3.8p1 and verifies its SHA-256 before extraction.
`--archive /path/to/Canna38p1.tar.xz` can supply the same archive offline.
Upstream source and generated output stay under `build/optional/canna/`.
Source files are verified against the fixed archive before building. Existing
source/target/dictionary/package directories are preserved: move them aside before
repeating the corresponding command.
The upstream dictionary generator embeds a creation time, so separate builds
need not produce identical dictionary bytes. Manifests record actual hashes.

The package contains `BIN/CANNA.X`, dictionaries under `SHARE/IME/CANNA/`,
writable `SHARE/IME/USER/` and `GROUP/` directories, plus `LICENSES/`,
`README.txt` and `MANIFEST.TXT`. All disk filenames use 8.3 names.
Copy the complete tree onto a disposable writable disk with sufficient capacity.
The current package needs roughly 1 MB in addition to the OS and shell; check
free capacity rather than assuming every application disk has room.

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

## Diagnostic

`build/optional/canna/target/CANCHK.X` is a separate local-engine diagnostic.
To include it in the optional package, use `package --with-diagnostic` instead of
`package`. Run `CANCHK A:\SHARE\IME`; success prints
`CANNA PASS local conversion`. It verifies that 漢字 is among the candidates for
かんじ using exact EUC-JP code units.

## Licenses

Adopted Canna core files retain the Canna Project/NEC permission notices.
Pubdic+ has its own permission notice. These components are not relicensed under
Fuman's MIT license. The generated package includes both notices and the SDK
runtime notices; retain them when redistributing generated files.
The GPL canuum frontend and zipcode-generation tools are not built by this recipe.
Downloading/building locally does not remove redistribution obligations.

References: [Canna 3.8p1](https://github.com/canna-input/canna/releases/tag/release-3.8p1),
[core conditions](https://github.com/canna-input/canna/blob/release-3.8p1/COPYRIGHT),
[Pubdic+ conditions](https://github.com/canna-input/canna/blob/release-3.8p1/dic/ideo/pubdic/COPYRIGHT).
