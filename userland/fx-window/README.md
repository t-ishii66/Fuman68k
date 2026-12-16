# FX-WINDOW experimental terminal desktop

FX-WINDOW is a lightweight text-cell desktop for Fuman68k, with movable windows
and up to two independent DOS-console SHELL sessions. It is **under development
and has not completed acceptance testing**. Use writable copies of disposable
images. This is not a general Human68k application windowing compatibility claim.

Known blockers: with two terminals, long keyboard input can become very slow or
lose characters, and the display can become black. Do not use this desktop for
normal work yet. Kana input has been observed, but kanji conversion, GCC
compilation from the desktop, and clean console restoration have not completed
acceptance testing.

## Build an image on Ubuntu

Use the same Ubuntu environment and installed SDK as the
[main build instructions](../../docs/BUILD.md). No second SDK or Docker setup is
needed. Run the commands below from the Fuman68k repository root with the SDK's
`m68k-xelf/bin` on `PATH`.

For an ASCII desktop without the Canna conversion backend:

```sh
make -C userland/fx-window image
```

The result is `build/fx-window/fxwin.xdf`.

For Japanese input, first prepare the pinned Canna library, dictionaries and
notices using the [Canna build instructions](../../docs/canna.md):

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

The launcher and server must stay together. If moving them to another boot
image, retain `/BIN/FXSRV.X`, `/BIN/SHELL.X` and enable `PROCESS` in `CONFIG.SYS`
before rebooting. The current launcher uses drive A. Other programs and
optional development tools are not added by this image target.

## Controls

- **F2**: restore a minimized terminal, or open another terminal if a worker is free.
- **F3**: focus the next visible terminal.
- **F4**: minimize the focused terminal.
- **F10**: request desktop shutdown.
- Click the **Terminal** icon to restore or open a terminal. Click a window to
  focus it; drag its title bar to move it. `[-]` minimizes and `[X]` requests closure.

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

The display uses the existing 768×512 text mode and a limited ANSI/CSI terminal
model. ASCII, half-width kana and two-cell Shift-JIS are supported. This is not a
complete VT100 emulation. Arbitrary Vim versions and general interactive editor
operation inside FX-WINDOW have not been accepted as working.

Only applications using supported DOS console input/output can be routed to
these terminals. Programs that access IOCS input, IOCS graphics or VRAM directly
are not contained in a window and can interfere with the desktop. Do not assume
that an application working on the ordinary Fuman console works in FX-WINDOW.

While FX-WINDOW terminal sessions exist, CTTY, DUP0, ASSIGN and DRVXCHG have
restrictions; unsupported changes are rejected. HDD current-directory operation
is not supported for these sessions. This is not a Unix process environment or
a security boundary. Available memory limits the applications that can run;
a two-terminal Canna configuration is not guaranteed to fit in 2 MiB.

## Tests and licenses

Optional host state tests require a host compiler with ASan/UBSan:

```sh
make -C userland/fx-window test HOST_CC=clang
```

These tests cover bounded terminal/window/input state and rendering logic;
they do not establish emulator or application acceptance.

The original FX-WINDOW code is MIT licensed; retain Fuman's [LICENSE](../../LICENSE).
The Canna variant also carries Canna Project/NEC and Pubdic+ notices, which remain
separate from MIT. Retain `/LICENSES` and applicable SDK runtime notices when
redistributing generated media. See the [Canna license summary](../../LICENSES/CANNA.md)
and [third-party terms](../../THIRD_PARTY.md). Building an image locally does not
remove those redistribution conditions.
