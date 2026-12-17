# FX-WINDOW experimental graphical desktop

FX-WINDOW is a lightweight **512×512, 16-color graphical desktop** for Fuman68k.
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
This graphical revision has not yet been accepted on MPX68K or ix68k.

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
- `/CONFIG.SYS`: background scheduling configuration, currently `PROCESS=8 2 10`.

FX-WINDOW manages applications, terminal sessions, windows, focus and their
cooperative shutdown policy. Fuman provides the underlying task switching,
EXEC lifecycle, supported console routing and protection of shared DOS state.
The desktop does not replace the kernel scheduler.

The launcher and server must stay together. If moving them to another boot
image, retain `/BIN/FXSRV.X`, `/BIN/SHELL.X` and enable `PROCESS` in `CONFIG.SYS`
before rebooting. The current launcher uses drive A. Other programs and
optional development tools are not added by this image target.

## Controls

- **F2**: restore a minimized terminal, or open another terminal if a worker is free.
- **F3**: focus the next terminal, restoring it if minimized.
- **F4**: minimize the focused terminal.
- **F10**: request desktop shutdown.
- Click the **Terminal** icon to restore or open a terminal. Click a window to
  focus it; drag its title bar to move it. The minimize button minimizes it,
  and the close button requests closure.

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

Start FX-WINDOW from the ordinary text console. It switches to a 512×512,
16-color graphics mode and owns the graphics framebuffer while running. Do not
run it with a RAM-disk driver that uses graphics VRAM. Existing graphics VRAM
contents are not preserved, so launching it over another graphical application
is unsupported. The console-entry profile restores its visible text planes,
screen mode, palettes, cursor, text bounds and color, and the mouse position
and visibility. Custom mouse patterns and bounds are not preserved. This does
not restore an arbitrary previous graphics environment.

Fonts are requested from the running machine's ROM through IOCS at runtime.
No ROM image or extracted ROM font data is included in the source or generated
FX-WINDOW image. Use the machine/emulator's appropriately supplied ROMs.

The terminal implements a limited ANSI/CSI model with ASCII, half-width kana and
two-cell Shift-JIS. It is not a complete VT100 emulation. Arbitrary Vim versions
and general interactive editor operation inside FX-WINDOW have not been
accepted as working.

Only applications using supported DOS console input/output can be routed to
these terminals. Programs that access IOCS input, IOCS graphics or VRAM directly
are not contained in a window and can interfere with the desktop. Do not assume
that an application working on the ordinary Fuman console works in FX-WINDOW.

While FX-WINDOW terminal sessions exist, CTTY, DUP0, ASSIGN and DRVXCHG have
restrictions; unsupported changes are rejected. HDD current-directory operation
is not supported for these sessions. Large window redraws are synchronous and can be visibly progressive on a
10 MHz 68000; smooth dragging is not guaranteed. This is not a Unix process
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
