# FX-WINDOW experimental graphical desktop

FX-WINDOW is a lightweight **768×512, 16-color graphical desktop** for Fuman68k.
It draws colored desktop icons, pixel window borders, title bars and buttons,
with up to two independent DOS-console SHELL sessions. The default terminal is
60 columns by 20 rows, using 8×16-pixel characters and 16×16-pixel Shift-JIS glyphs.
Window decorations are graphical; only terminal contents use a character grid.

This implementation is **under development**. The initial desktop checks
below have passed, but it remains experimental. Use writable copies of
disposable images. It does not claim general Human68k application windowing
compatibility.

Selected emulator checks have confirmed two real SHELL sessions, independent
working directories, keyboard focus/minimize/restore, long command input,
Canna kanji conversion and GCC assembly generation. Another terminal remained
responsive while a CPU-bound application ran. The ASCII desktop has run with
2 MiB RAM; two-terminal Canna input has run with 4 MiB. The compiler check
used 12 MiB. Mouse focus, dragging, minimize, icon restore, close requests
and terminal recreation have been checked on the 2 MiB ASCII configuration.
Cooperative shutdown and ordinary-console input after restoration have been
checked on both configurations; desktop relaunch was checked on the ASCII
configuration. These selected checks used MAME 0.242 and do not establish
general application compatibility.
The 768×512 desktop, Vim launcher and Japanese input have also been checked on
ix68k with a 10 MHz MC68000 and 4 MiB RAM. MPX68K acceptance is still pending.

## Build an image on Ubuntu

Use the same Ubuntu environment and installed SDK as the
[main build instructions](BUILD.md). No second SDK or Docker setup is
needed. Run the commands below from the Fuman68k repository root with the SDK's
`m68k-xelf/bin` on `PATH`.

For an ASCII desktop without the Canna conversion backend:

```sh
make -C userland/fx-window image
```

The result is `build/fx-window/fxwin.xdf`.

The default renderer draws directly into the four bitmapped text-VRAM planes;
it uses simultaneous-plane writes and write masks for fills and glyphs. This
is a pixel GUI, not a character-cell window display. The legacy 512×512 GVRAM
renderer can be selected with `FX_TVRAM=0` and a separate `OUTPUT` directory.

For Japanese input, first prepare the pinned Canna library, dictionaries and
notices using the [Canna build instructions](canna.md):

```sh
python3 -B tools/optional/canna.py ensure --host-cc cc
make -C userland/fx-window FX_CANNA=1 OUTPUT=../../build/fx-window-canna image
```

The result is `build/fx-window-canna/fxwin.xdf`. This variant links the local Canna
engine into the GUI server and adds dictionaries under `/SHARE/IME` and their
notices under `/LICENSES`. It does not need a separately installed resident
`CANNA.X --install` service. Without the backend, FX-WINDOW remains usable for
ASCII input; the Japanese input toggle does not enable conversion.

Both images contain:

- `/FXWIN.X`: a small foreground launcher, selected as the boot program.
- `/BIN/FXSRV.X`: the resident desktop and terminal server.
- `/BIN/SHELL.X`: the actual Fuman shell executed by each terminal worker.
- `/BIN/VIMFX.SH` and `/BIN/FXVIM.RC`: launcher/settings for the optional Vim below;
  the Vim executable is supplied separately.
- `/CONFIG.SYS`: background scheduling configuration, currently `PROCESS=8 2 10`.

FX-WINDOW manages applications, terminal sessions, windows, focus and their
cooperative shutdown policy. Fuman provides the underlying task switching,
EXEC lifecycle, supported console routing and protection of shared DOS state.
The desktop does not replace the kernel scheduler.

The launcher and server must stay together. If moving them to another boot
image, retain `/BIN/FXSRV.X`, `/BIN/SHELL.X` and enable `PROCESS` in `CONFIG.SYS`
before rebooting. The current launcher uses drive A. Other programs and
optional development tools are not added by this image target.

## Optional Vim inside a terminal

The selected native X68000 **Vim 3.0 x68.7** build (277,386-byte `VIM.X`) has
been checked inside an FX-WINDOW terminal: editing, saving, quitting, all four
arrow keys and Canna input in Insert mode. This does not certify arbitrary Vim
ports. Use at least 4 MiB for the tested Canna-plus-Vim configuration.

The desktop image does **not** include Vim. Prepare the matching Vim binary,
source/patches and notices separately, following the
[development-tool input and license guidance](DEVTOOLS.md). Place `VIM.X` in
`B:\BIN`; keep its notices and linked-runtime notices on B and corresponding
sources alongside any distributed image. A full development kit and the Canna
dictionaries need not fit together on one floppy.

For example, after building the desktop above, prepare a separate B image from
the repository root. `$HOME/fuman-devkit` is your separately prepared input:

```sh
mkdir -p build/fx-vim-b/BIN build/fx-vim-b/LICENSES
cp "$HOME/fuman-devkit/bin/VIM.X" build/fx-vim-b/BIN/
cp -a "$HOME/fuman-devkit/notices/b/." build/fx-vim-b/LICENSES/
cp LICENSE build/fx-vim-b/LICENSE
cp LICENSES/elf2x68k-src-LICENSE.txt build/fx-vim-b/LICENSES/SDK-BSD.TXT
cp LICENSES/COPYING.NEWLIB-4.5.0.20241231.txt build/fx-vim-b/LICENSES/NEWLIB.TXT
cp LICENSES/GCC-13.4.0-COPYING3.txt build/fx-vim-b/LICENSES/GCC-GPL.TXT
cp LICENSES/GCC-13.4.0-COPYING.RUNTIME.txt build/fx-vim-b/LICENSES/GCC-RT.TXT
printf 'Hello from FX-WINDOW.\r\n' > build/fx-vim-b/HELLO.TXT
python3 -B tools/mkxdf128.py build/boot.bin build/loader.bin build/SHELL.X build/fx-vim-b.xdf --user-entry --tree build/fx-vim-b
```

Insert the FX-WINDOW image in drive 0 (A) and `build/fx-vim-b.xdf` in drive 1
(B), reset, then enter this at the window's SHELL prompt:

```text
SHELL A:/BIN/VIMFX.SH B:\HELLO.TXT
```

The wrapper sets the default 60-column, 20-row terminal size and B/A command
search path. It uses `vim -d -n -T builtin_x68k`: **`-d` is this port's DOS-output
option**, required to route output into the graphical terminal. The supplied
settings disable its legacy FEP calls (`fc=0`), select Shift-JIS (`kt=1`), disable
backup files, and match arrow-key escape sequences. Starting this Vim directly
without the adapter can write to the physical console instead.

Press `i` to insert, Esc to return to Normal mode, and `:wq` then Enter to save
and quit. With the Canna desktop, enable **Ctrl+Space only in Insert mode** and
turn it off before returning to Normal mode. This uses the desktop's Canna
backend, not a separately installed console FEP. Files remain Shift-JIS.

## Controls

- **F2**: restore a minimized terminal, or open another terminal if a worker is free.
- **F3**: focus the next terminal, restoring it if minimized.
- **F4**: minimize the focused terminal.
- **F10**: request desktop shutdown.
- Click the **Terminal** icon to restore or open a terminal. Click a window to
  focus it; drag its title bar to move its outline, then release the mouse
  button to commit the move. An unchanged, fully visible focused top window
  reuses its rendered image; other moves redraw normally. Esc cancels a move.
  Other keys cancel the move before being delivered normally. The minimize
  button minimizes the window, and the close button requests closure.

While dragging, application execution and output collection continue, but screen
updates are deferred until release or cancellation. The preview is only a thin
outline; terminal text is not repainted on every mouse movement. Horizontal dragging
uses two-pixel steps; vertical dragging uses single-pixel steps.

Closing a window or pressing F10 marks its title with an exit request. This
initial version does not inject `exit` or other text and does not forcibly kill
running programs. Finish the foreground editor or command normally, then type
`exit` at the shell prompt. Keyboard input remains available while closure is
pending. F10 requests this for all terminals; the desktop releases its resident
tasks and shared channel after every shell has exited.

With a working Canna backend and dictionaries, **Ctrl+Space** toggles Japanese
input for the focused terminal. Type romaji, press Space to convert, and press
Space again to cycle candidates. Enter commits the text; press Enter again to
submit the shell command. Backspace edits the reading and Esc cancels conversion
or preedit. The status row shows input mode and preedit. Text sent to applications
is **Shift-JIS**, not UTF-8. Input state is separate for each terminal.

## Current limits

Start FX-WINDOW from the ordinary text console. It uses the 768×512 text-VRAM
bitmap with 16 palette colors and owns all four text planes while running.
Graphics and sprites are hidden. Launching it over another graphical application
is unsupported. The console-entry profile restores all four visible text planes,
screen mode, palettes, cursor, text bounds and color, and the mouse position
and visibility. Custom mouse patterns and bounds are not preserved. This does
not restore an arbitrary previous graphics environment. The optional legacy
GVRAM renderer clears graphics VRAM and must not be combined with a RAM-disk
driver that uses that memory.

Fonts are requested from the running machine's ROM through IOCS at runtime.
No ROM image or extracted ROM font data is included in the source or generated
FX-WINDOW image. Use the machine/emulator's appropriately supplied ROMs.

The terminal implements a limited ANSI/CSI model with ASCII, half-width kana and
two-cell Shift-JIS, with selected Human68k/Vim cursor and line controls. It is
not a complete VT100 emulation. Editor acceptance is limited to the Vim build
and adapter described above.

Only applications using supported DOS console input/output can be routed to
these terminals. Programs that access IOCS input, IOCS graphics or VRAM directly
are not contained in a window and can interfere with the desktop. Do not assume
that an application working on the ordinary Fuman console works in FX-WINDOW.

While FX-WINDOW terminal sessions exist, CTTY, DUP0, ASSIGN and DRVXCHG have
restrictions; unsupported changes are rejected. HDD current-directory operation
is not supported for these sessions. Terminal scrolling reuses retained pixels,
repaints changed cells and skips fully hidden output. Updates wholly inside the
top terminal also skip the desktop, lower windows and window decorations.
When moving a clean, fully visible focused top window, the compositor copies
its existing pixels and repaints only the background exposed at the old
position. Pending output, changed contents/cursor, focus changes, or other damage
use the normal repaint path to avoid reusing stale pixels.

In selected 60×20 dense-terminal tests on a 10 MHz MC68000, ten diagonal moves
with two-pixel horizontal steps took 18.56 simulated seconds with full repainting
versus 5.35 seconds with image reuse. Ten horizontal moves took 18.60 versus
5.29 seconds. The same renderer, contents and movement path were used for both
strategies; native checks found no pixel differences.
These are rendering-only measurements, not emulator wall-clock or end-to-end
interaction guarantees. They do not establish parity with other window systems.

Large window redraws and copies remain synchronous. Initial display and moves
that require a full repaint can still be visibly progressive on a 10 MHz 68000.
This is not a Unix process
environment or a security boundary. Available memory limits the applications that can run;
a two-terminal Canna configuration is not guaranteed to fit in 2 MiB.

## Tests and licenses

Optional host state tests require a host compiler with ASan/UBSan:

```sh
make -C userland/fx-window test HOST_CC=clang
```

These tests cover bounded terminal/window/input state, pixel layout, graphical
rendering and framebuffer transfer logic;
they do not establish emulator or application acceptance.

The original FX-WINDOW code is MIT licensed; retain Fuman's [LICENSE](../LICENSE).
The Canna variant also carries Canna Project/NEC and Pubdic+ notices, which remain
separate from MIT. Retain `/LICENSES` and applicable SDK runtime notices when
redistributing generated media. See the [Canna license summary](../LICENSES/CANNA.md)
and [third-party terms](../THIRD_PARTY.md). Building an image locally does not
remove those redistribution conditions.
