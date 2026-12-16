# File encoding conversion

The standard image includes `BIN/KCONV.X`, an original converter for Shift-JIS,
EUC-JP and UTF-8. It converts file contents; filenames and the Human68k console
ABI remain unchanged. Input and output encodings must be specified explicitly.

```text
A:\BIN\KCONV.X -f sjis -t utf8 B:\EDIT.TXT B:\UTF8.TXT
A:\BIN\KCONV.X -f utf8 -t sjis B:\UTF8.TXT B:\EDIT2.TXT
A:\BIN\KCONV.X -f sjis -t euc  B:\EDIT.TXT B:\EUC.TXT
A:\BIN\KCONV.X -f euc  -t sjis B:\EUC.TXT B:\EDIT3.TXT
A:\BIN\KCONV.X -f euc  -t utf8 B:\EUC.TXT B:\UTF82.TXT
A:\BIN\KCONV.X -f utf8 -t euc  B:\UTF8.TXT B:\EUC2.TXT
```

Use a separate writable work disk, such as B, for your text files. The standard
image contains large Canna dictionaries and has little free space.
`--help` shows the command syntax. Encoding names are case-insensitive; accepted
aliases include `shift-jis`, `shift_jis`, `euc-jp`, `euc_jp` and `utf-8`.
Both operands must be seekable files, not standard input/output or devices.

## Preserve the original

OUTPUT must not already exist, including a differently cased name for INPUT.
The tool reads and validates the entire input before creating a new output,
then rewinds and converts it. Invalid input and unrepresentable characters are
errors; no replacement character or silent omission is used. A failed second
pass attempts to remove its newly created output. A disk failure may also
prevent cleanup; in that case an explicit incomplete-output warning is printed.
Existing input and output files are never intentionally overwritten.

Line endings (LF or CRLF), ASCII controls including NUL/1A, and half-width kana
are preserved. A leading UTF-8 BOM is accepted and removed; UTF-8 output has no
BOM. A U+FEFF elsewhere is ordinary content. No Unicode normalization or kana
width conversion is performed.

## With the current Vim

Convert UTF-8 to a new Shift-JIS file before editing with the current Vim3.
After saving, convert that file to a new UTF-8 file. This tool does not make the
legacy console or Vim itself UTF-8 capable. In the kanji-enabled X68000 Vim3
port, run `:set kt=1` before entering Japanese to initialize Shift-JIS handling.

## Character coverage

- Shift-JIS: ASCII/JIS X 0201 kana and JIS X 0208.
- EUC-JP: the same repertoire plus JIS X 0212 (SS3).
- UTF-8: strict Unicode scalar values, including supplementary characters.

CP932/Windows-31J vendor extensions and JIS X 0213 are not supported. UTF-8 text
with characters outside the chosen legacy repertoire, including emoji, cannot
be converted to that legacy encoding and produces an error. Valid supplementary
characters can still pass through UTF-8 to UTF-8.

ASCII byte5C is U+005C backslash even when a machine font displays a Yen glyph;
byte7E is U+007E tilde. The ambiguous U+00A5/Yen and U+203E/overline aliases are
not silently converted to these ASCII bytes. Unicode-to-JIS encoding chooses
the JIS0208 mapping before JIS0212 duplicates, and ASCII for JIS0212's U+007E
alias. Thus noncanonical byte representations need not round-trip byte-for-byte.

Errors identify a zero-based byte offset in the original input. Exit statuses:

| Status | Meaning |
| --- | --- |
| 0 | Success |
| 1 | File I/O, seek or output-creation failure |
| 2 | Invalid command arguments |
| 3 | Invalid or truncated input sequence |
| 4 | Character not representable in the selected output encoding |

## Build and licenses

The ordinary SDK build compiles the checked-in source and compact mapping
header; generating this component needs no network access. `make build/KCONV.X`
builds the command alone. `make WITH_KCONV=0` omits it from the standard image.
Custom `PROGRAM=` images omit it by default; opt in with `WITH_KCONV=1`.

Original converter and packaging code are MIT. Mapping data derives from the
Unicode Consortium's [JIS0208](https://www.unicode.org/Public/MAPPINGS/OBSOLETE/EASTASIA/JIS/JIS0208.TXT)
and [JIS0212](https://www.unicode.org/Public/MAPPINGS/OBSOLETE/EASTASIA/JIS/JIS0212.TXT)
tables and retains [Unicode License V3](../LICENSES/Unicode-3.txt). The JIS0208
2140 mapping is explicitly corrected from U+005C to U+FF3C, matching modern
strict Shift-JIS/EUC-JP usage. The header records upstream URLs, hashes and the
modification. SDK/runtime notices are also included in the generated package.

For maintainer regeneration, `python3 tools/kconv_tables.py --fetch --audit`
fetches pinned official data into ignored build output. `--check --audit`
verifies cached regeneration. Hash mismatches stop rather than silently changing
the mapping or license. Retain `LICENSES`, `KCONV.TXT` and `KCINFO.TXT` when
redistributing the generated package.
