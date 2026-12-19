# FX-WINDOW experimental desktop

[日本語](fx-window.ja.md)

FX-WINDOW is a **768×512 16-level grayscale pixel GUI** for Fuman68k. It provides two
independent DOS-console application workers, graphical windows, a shared text
clipboard and a small Files browser. Terminal windows use 60×20 cells with
8×16 ASCII and 16×16 Shift-JIS glyphs. It is under development; behavior and
these instructions may change. Use disposable writable disk copies.

![FX-WINDOW with a SHELL.X terminal and the Files browser](images/fx-window.png)

The experimental grayscale desktop running on ix68k.

## Build on Ubuntu

Follow the [Ubuntu SDK setup](BUILD.md), then run from the repository root:

```sh
make -C userland/fx-window image
```

The first build downloads the public Vim source archives. Docker and Human68k
system files are not required. For a first run, copy the generated image:

```sh
cp build/fx-window/fxwin.xdf build/fx-window/fxwin-run.xdf
```

Insert `fxwin-run.xdf` into the emulator's **floppy drive 0 (A:)** and boot from
that drive. Start with an X68000/68000 configuration and **4 MiB RAM** so that
Vim can also run. Firmware must be supplied separately; it is not included.
The desktop starts automatically. F5 opens Files; enter `ls BIN` or
`vim NOTES.TXT` in the terminal to try the bundled tools.

Boot `build/fx-window/fxwin.xdf`. This includes `/FXWIN.X` (launcher),
`/BIN/FXSRV.X` (resident desktop), `/BIN/SHELL.X`, `/BIN/VIMFX.SH`,
`/BIN/LS.X`, `/BIN/CAT.X`, `/BIN/VIM.X`, Vim help/configuration, licenses and
`CONFIG.SYS` with `PROCESS=8 2 10`. The default is one bootable A disk without Canna.
The build automatically obtains and rebuilds the selected Vim port from pinned
public sources; a separate Vim disk is not required.
Build the kernel and FX components together; avoid mixing components from
different development snapshots. The launcher currently expects drive A. It manages applications and sessions;
Fuman supplies task scheduling, EXEC lifecycle and supported console routing.

To build the optional local Canna engine and dictionaries instead:

```sh
make -C userland/fx-window FX_CANNA=1 OUTPUT=../../build/fx-window-canna image
```

Insert `build/fx-window-canna/fxwin.xdf` in A and the automatically generated
`build/fx-window-canna/fxwin-ime.xdf` in B, then boot A. The A disk contains the
minimum tools and Canna engine; B contains the dictionaries and their notices.
Keep B inserted while Japanese input is in use. This variant does not need a
separate `CANNA.X --install` service. See [Canna setup and licenses](canna.md).
The ASCII desktop targets 2 MiB; use at least 4 MiB for Canna and Vim.
Guest GCC and make are additional tools; see [development tools](DEVTOOLS.md).
Both generated disks retain writable space, but larger applications and compiler
output may require additional storage.

## Windows and terminals

- F2: restore a minimized terminal or open a SHELL if a worker is free.
- F3: focus the next terminal. F4: minimize the focused window.
- F5 or the Files icon: open or restore the Files browser.
- F10: request shutdown. Close editors normally, then type `exit` in each SHELL.
- Both desktop icon pictures and their labels are clickable.
  Clicking an exposed part of a background window focuses it and raises it to
  the front on button press. Drag the title bar's outline and release to move. Esc cancels.
  Horizontal dragging uses two-pixel steps. Minimize and close buttons are in
  the title bar. A terminal close requests cooperative exit, without killing it.

Idle terminal reads sleep until input readiness wakes them; output readiness
wakes a blocked writer. These notifications do not cancel explicit DOS sleeps
or task suspension. Workers run real DOS applications. Only supported console I/O is redirected.
Applications accessing physical IOCS input, graphics or VRAM can disturb the
whole desktop. This is not general Human68k GUI compatibility or a Unix process
security boundary. Working directories are separate for the terminal sessions;
HDD current-directory operation is not supported for them. CTTY, DUP0, ASSIGN
and DRVXCHG have restrictions while sessions are active.

## Copy and paste

First click to focus the terminal. Drag inside its text area, then release to copy the inclusive range.
Selection follows reading order; the outline encloses the selected rows and can
also enclose unselected edge cells on a multiline selection. Esc cancels.
The visible terminal is snapshotted at mouse-down. Applications keep running
and output is collected, but painting waits until selection ends.

Focus another terminal and press **Ctrl+Shift+V** to paste. Clipboard text is
Shift-JIS; double-width characters are not split. Row ends become Return, row
trailing spaces are trimmed, and no final Return is appended. Multiline paste
therefore submits completed lines to the receiving shell/editor. The receiving
application controls indentation and other interpretation. IME conversion is
bypassed for pasted text. Queue-full input is retried in bounded chunks.

The clipboard is internal to FX-WINDOW, covers the displayed terminal cells
only, and is discarded on desktop exit. Host OS clipboard integration,
scrollback selection and copying from the Files window are not implemented.

## Files browser

Directory entries are read in bounded batches and the completed list is drawn
once, rather than repainting it for every entry. Browser rows update the cell
surface directly and only changed cells request repainting; an identical listing
does not clear the surface. They do not pass through the ANSI terminal parser. Files maintains its own absolute path and search record without changing any
terminal's working directory. The first 128 entries are shown; larger lists
are explicitly marked as truncated. Up/Down select and scroll; clicking a row
selects it. Enter opens a directory; Backspace goes to its parent. F9 switches
between floppy drives A and B. HDD browsing is not certified.

The graphical toolbar provides **Open, Up, A:, B:, Copy, Rename, Mkdir and
Reload**. The small up/down buttons move the selection. Click a row to select
it (the row is highlighted); double-click the same row within 600 ms, or press
Open, to open it. A directory opens in the Files window; an `.X` or `.R`
launches in a free application worker. Selection changes redraw only the old
and new rows. A dedicated mouse task records button transitions and their
timestamps while the desktop draws, retaining short double-clicks.
Up returns from preview or goes to the parent directory.
Open accepts a destination prompt and Up cancels it.

Enter on `.X`/`.R` starts it directly in a **free** application worker, leaving
existing terminals alone. With both workers occupied, finish an application
first. Other files show a sanitized preview of the first 2 KiB, limited to the
visible rows. Backspace/Esc returns from preview. This preview does not edit.

- F6: copy the selected regular file to a new absolute pathname.
- F7: rename the selected regular file using an absolute destination pathname.
- F8: create a directory at an absolute pathname.

Type a destination such as `A:\WORK\COPY.TXT`, then Enter; Esc cancels the
prompt. Copies use exclusive creation and do not overwrite an existing file.
Each event-loop pass transfers at most 512 bytes. Source files are retained;
a failed or cancelled copy reports that its destination may be partial.
Rename errors, including unsupported cross-drive moves, are reported. Closing
Files cancels its pending copy and closes handles. Directory copying, recursive
operations, deletion, drag-and-drop and cross-drive moves are not implemented.

<a id="optional-vim-and-japanese-input"></a>

## Vim and optional Japanese input

The default image includes the selected **Vim 3.0 x68.7** port and its matching
help and settings. In either terminal, run:

```text
vim A:\HELLO.TXT
```

The integrated entry selects FX's 60×20 cells, DOS output routing and matching
arrow sequences automatically. It selects Shift-JIS and disables Vim's legacy
FEP interface. No wrapper command or separate Vim disk is needed. An existing
`VIMINIT` setting overrides the default configuration. Use `i` to insert, Esc for
Normal mode, and `:wq` to save and quit.

In a Canna desktop, Ctrl+Space toggles Japanese input for the focused terminal.
Type romaji, Space to convert/cycle, Enter to commit; another Enter submits.
Backspace edits and Esc cancels. Toggle on only in Vim Insert mode and off
before returning to Normal mode. Each terminal has independent preedit state.
Files remain Shift-JIS. This does not use the separately resident console FEP.

## Display, performance and restoration

Start from the ordinary text console. The default renderer accesses bitmapped
text VRAM directly; graphics and sprites are hidden. Sixteen distinct gray palette values use the existing four-plane backend.
Changing from the previous black/white palette does not reduce copy traffic. Glyphs come from runtime IOCS calls; no ROM or
extracted fonts are included. The console-entry profile restores four visible
text planes, palettes, screen mode, cursor, bounds/color and mouse position
and visibility. Custom mouse patterns/bounds and arbitrary prior graphics
applications are not restored. The legacy `FX_TVRAM=0` backend clears GVRAM;
do not combine it with a RAM-disk driver using that memory.

Dirty cells, occlusion, retained scrolling and clean top-window image reuse
reduce repainting. Opaque windows hide lower windows and desktop areas from
drawing; highly fragmented regions use a bounded fallback to preserve all pixels.
Large repaints remain synchronous and visibly progressive
on a 10 MHz MC68000. The terminal supports selected ANSI/CSI and Human68k/Vim
controls, not complete VT100 behavior. Arbitrary Vim ports are not certified.

Earlier TVRAM checks covered two SHELLs, Vim editing/saving, Canna, dragging and
normal console restoration (2 MiB ASCII / 4 MiB Canna; a compiler experiment used
12 MiB). Selected MAME checks on the earlier black/white build also confirmed terminal-to-terminal paste,
Files copy/rename/preview without changing a shell directory, application launch,
and Canna input saved by Vim. These checks do not certify all failure cases. Actual hardware,
X68000Z and current MPX68K acceptance remain pending.

## Tests and licenses

```sh
make -C userland/fx-window test HOST_CC=clang
```

Host ASan/UBSan tests cover terminal/window state, drawing and transfers,
clipboard boundaries, bounded directory scans and file-operation failure paths.
They do not replace emulator/application checks. Original FX-WINDOW code is
[MIT](../LICENSE); retain the [SDK and third-party notices](../THIRD_PARTY.md)
and the [Canna notices](canna.md#licenses) where applicable. Local image building
does not remove redistribution obligations.
