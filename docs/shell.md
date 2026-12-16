# SHELL 0.7.0

The default disk includes SHELL.X. Run a script with `SHELL DEMO.SH [args]`,
or a single command with `SHELL -c command` (also `/c`).

## Startup script: AUTOEXEC.SH

Interactive SHELL startup reads **`A:\AUTOEXEC.SH`** before the first prompt.
Filenames are case-insensitive. If the file is absent, startup proceeds normally.
It uses the same syntax and limits as an explicitly invoked script.
For example:

```sh
# A:\AUTOEXEC.SH
path A:\BIN
FLAG=YES
export FLAG
echo Fuman68k is ready
```

Startup runs in the interactive SHELL process: environment, PATH, drive and
working-directory changes remain available at the prompt. `exit N` ends the
startup script, not the interactive shell. Script errors are reported and the
prompt remains available; a nonzero final status is also displayed.
Single-command (`-c` / `/c`) and explicit-script invocations do not run AUTOEXEC.SH.
The former `FUMAN.RC` startup file is no longer read. This is not Human68k
AUTOEXEC.BAT syntax; CONFIG.SYS driver configuration is separate.

To include only the startup file in a new disk (without Canna or extra tools),
first run `make WITH_CANNA=0`, then use:

```sh
python3 tools/mkxdf128.py build/boot.bin build/loader.bin build/SHELL.X build/with-startup.xdf --user-entry --file /path/to/AUTOEXEC.SH
```

## Script syntax

Script mode reads one file (maximum 16384 bytes), rejects NUL/read/close/size
errors, and validates the entire syntax before running commands. It accepts LF
and CRLF, an optional final newline, blank lines, `#` comments at word boundaries,
and a first-line `#!/bin/sh` comment. Commands occupy separate physical lines;
maximum line length is255 bytes,256 nonempty lines,32 words per command and255
bytes per expanded word. Control nesting is limited to8, and4096 interpreter
steps bound execution. A child process can still wait indefinitely; this is not
an asynchronous child timeout or multitasking implementation.

Supported script constructs:

```
NAME="two words"
export NAME
export OTHER=value
if test "$1" = yes
then
    echo "$NAME"
else
    echo no
fi
for item in one 'two words' three
do
    echo "$item"
done
exit 0
```

`then`, `else`, `fi`, `do`, and `done` must be on separate lines. `then` / `do`
must immediately follow their opening line, ignoring blank/comment lines.
Blocks may nest. `if` accepts one simple builtin or external condition command;
zero selects the then branch. `test` must exist on PATH. `[ ... ]` rewrites to
`test ...` only when its final argument is `]`. The loop expands its word list
once. Empty loops and false conditions with no else return0. No implicit stop
occurs on a child's nonzero status: the next command runs and `$?` reports the
last status. Final status is the last command, or `exit` / `exit N` (N0..255).
Syntax errors return2 with the physical line number; bounded expansion/argument,
environment-update, fatal IO-restore or step-limit failures return2 with a line
number. Script open/read errors return127. Existing lookup/exec diagnostics and
127/126 status mappings are retained. Single-command `-c` still rejects `exit N`;
the new exit operand is script-specific.

Script quoting supports concatenated single/double/unquoted fragments, empty
quoted arguments, `$0`, `$1`..`$9`, `$#`, `$?`, and `$NAME`. Single quotes prevent
expansion. Undefined variables expand to empty. `NAME=value` must occupy one
lexical word; assignment prefixes before another command are unsupported.
This differs from POSIX local-variable scope: assignments update the inherited
DOS environment immediately; all variables are
exported, so `export NAME` validates the name and `export NAME=value` assigns.
No shell-local variable store is implied. `:` is a no-op with no arguments.

This is a documented POSIX subset: expansions preserve one lexical word (there
is no IFS splitting), and script words have no filename glob expansion. Existing
interactive echo globbing remains unchanged. Use a literal for-list. `$10` means
`$1` followed by `0`; brace expansion, `${...}`, `$@`, `$*`, `$$`, `$!`, and `$-`
are rejected. No command substitution, backticks, pipes, redirections, `&&`,
`||`, semicolons, subshells, functions, while/until/case/elif, break/continue, or
line continuation. Unsupported syntax is diagnosed before execution. Conditions
using `exit` are rejected (it is a script statement, not a condition builtin). Unknown
ordinary command names are still looked up externally, with ordinary127 errors.

Human paths are preserved: backslash before ordinary letters stays a backslash,
including `B:\WORK\HELLO`. Backslash escapes quote/dollar/backslash, and outside
quotes also whitespace/#/*/?. Forward slashes in `cd` paths are normalized to backslashes.
There is no general POSIX escape language. External arguments are emitted using
the existing SDK's double-quoted argument convention; literal double quotes in
external argument values are rejected, not silently misencoded. `cd`, `path`,
and `set` accept at most one decoded argument in script mode. Echo accepts its
ordinary decoded arguments and optional-n, with no second expansion. No external
argv/path changes occur in interactive or-c mode.

Build and selected tests are provided by the root Makefile (`make`, `make test`).

Explicit scripts execute in their SHELL process: cd and environment changes affect its later
commands and child processes, and do not intentionally update the caller shell. AUTOEXEC.SH is the exception
described above: it runs in the interactive shell itself.
Nested scripts can be invoked explicitly with SHELL; each new process has its own
script/argv buffer and inherited environment copy. Script text is fully loaded
and its descriptor closed before commands run, leaving fd0 available for child
stdin. Redirection is not supported. Standard descriptors are saved and restored
around external execution.

Current-directory `ls` accepts `-l`, `-F`, `-l -F` and `-lF` in the shell.
`-l` shows DOS directory/read/write attributes, byte size and modification date/time;
it does not invent Unix owners or permissions. `-F` appends `/` to directories
and `*` to `.X`/`.R` executable names. Bare `ls` retains its directory `/` suffix.
Other options and path operands require an external `LS.X` on the command path.

For BIN tools, Canna and full startup configuration, see [tool-disk recipes](XDF-GUIDE.md) ([日本語](XDF-GUIDE.ja.md)).
