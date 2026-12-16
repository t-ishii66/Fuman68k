# Optional Canna local conversion engine

Canna is an optional dependency downloaded from its official release. Its source,
dictionaries and executable are not bundled in the Fuman68k repository or the
normal boot image. The current adapter builds a local-engine diagnostic,
**not a system-wide Japanese input method**.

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

The fetch command pins Canna 3.8p1 and verifies its SHA-256 before extraction.
`--archive /path/to/Canna38p1.tar.xz` can supply the same archive offline.
All upstream sources and generated output stay under `build/optional/canna/`.
The upstream dictionary generator embeds a creation time; separate builds need
not produce identical dictionary bytes. Manifests record each build's actual hashes.
Existing source/target/dictionary/package directories are preserved: move them
aside before repeating the corresponding command. Do not edit downloaded source;
the target build checks its adopted source files against the pinned archive.

The package directory contains:

- `BIN/CANCHK.X`: a diagnostic that searches the standard dictionary for 漢字
  from the reading かんじ and checks the returned EUC-JP code units.
- `SHARE/IME/CANNA/`: grammar, standard iroha dictionary, frequency file and index.
- `SHARE/IME/USER/` and `GROUP/`: writable dictionary directories.
- `LICENSES/`, `README.txt` and `MANIFEST.TXT`: notices and component hashes.

Copy this tree onto a disposable writable disk with sufficient capacity.
From SHELL, with that disk on drive A, run:

```text
A:\BIN\CANCHK.X A:\SHARE\IME
```

The executable must be on PATH, or invoked using its full path. Success prints
`CANNA PASS local conversion`. A successful diagnostic does not provide keyboard
composition, candidate UI, Shift-JIS application input or a Human68k FEP API.
The diagnostic uses a local dictionary and needs no network server.
It does not enable learning. Canna can create dictionary directories during
initialization, so use writable copies rather than original media.

## Licenses

Canna's adopted core uses the original Canna Project/NEC permission notices.
The standard Pubdic+ dictionary has its own permission notice. Preserve both;
these components are not relicensed under Fuman's MIT license. The generated
package includes their notices and the SDK runtime notices.
The GPL canuum frontend and zipcode-generation tools are not built by this recipe.
Downloading/building locally does not remove redistribution obligations.

References: [Canna 3.8p1](https://github.com/canna-input/canna/releases/tag/release-3.8p1),
[core conditions](https://github.com/canna-input/canna/blob/release-3.8p1/COPYRIGHT),
[Pubdic+ conditions](https://github.com/canna-input/canna/blob/release-3.8p1/dic/ideo/pubdic/COPYRIGHT).
