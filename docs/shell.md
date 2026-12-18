# SHELL 0.7.0

[日本語](shell.ja.md)

The default interactive disk includes SHELL.X and the external LS.X, CAT.X and
VIM.X in `A:\BIN`. SHELL defaults an absent `path` environment variable to
`A:\BIN`, preserving an existing value. Run a script with `SHELL DEMO.SH [args]`,
or a single command with `SHELL -c "echo sub"` (also `/c`). The command must be a single argument:
quote the complete command string when it contains spaces, for example
`SHELL -c "ls -l"`. `SHELL -c echo sub` is rejected with usage status 2.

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

To add your startup file to the standard interactive disk, prepare an extra tree:

```sh
mkdir -p build/startup-root
cp /path/to/AUTOEXEC.SH build/startup-root/AUTOEXEC.SH
make TREE=build/startup-root OUTPUT=build/with-startup.xdf
```

This retains the minimum external commands and Vim, without Canna by default.
See the [Canna guide](canna.md) for the optional program/dictionary disk pair.

## Environment inspection

Use `set` at the interactive prompt to list the current process environment as
`NAME=value` lines, or `set FLAG` to print that exact variable. Names are
case-sensitive, as with the DOS environment API. An unset name returns status 1
with a diagnostic. `set NAME=value` assigns it; an empty value removes it.
This lets you inspect changes retained from AUTOEXEC.SH without variable
expansion. `export` and `:` are script-only commands listed as such by `help`.

## Conditions

`test` and `[ ... ]` work in interactive, `-c` and script modes. They return 0
for true, 1 for false and 2 for invalid syntax or unsupported operators. Supported
forms are an empty argument list, one nonempty string, `!`, `-n`/`-z`, string
`=`/`!=`, signed 32-bit integer `-eq`/`-ne`/`-lt`/`-le`/`-gt`/`-ge`, and DOS
path tests `-e` (exists), `-f` (file) and `-d` (directory).
`-a`, `-o`, grouping parentheses and other Unix file attributes are not supported.
A valid `test` or `[ ... ]` does not print true/false or its status. In an
interactive session its return value is not displayed, and `echo $?` does not
expand there. To inspect a result in a script:

```sh
test a = b
echo $?
```

This prints `1`. Alternatively, invoke `SHELL -c "test a = b"` from a calling
process and inspect that child process's exit status; the ordinary interactive
SHELL reports the external command's status. The `-c` instance itself does not
print a syntactically valid condition's status. See the quoting and expansion
distinction below before using shell variables.

## Script syntax

Script mode reads one file (maximum 16384 bytes), rejects NUL/read/close/size
errors, and validates the entire syntax before running commands. It accepts LF
and CRLF, an optional final newline, blank lines, `#` comments at word boundaries,
and a first-line `#!/bin/sh` comment. Commands occupy separate physical lines;
maximum line length is 255 bytes, 256 nonempty lines, 32 words per command and 255
bytes per expanded word. Control nesting is limited to 8, and 4096 interpreter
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
zero selects the then branch. `test` and `[ ... ]` are builtins, so the example
does not require an external TEST.X. The bracket form requires a final `]`. The loop expands its word list
once. Empty loops and false conditions with no else return 0. No implicit stop
occurs on a child's nonzero status: the next command runs and `$?` reports the
last status. An unknown condition command prints a lookup-error diagnostic and
returns condition status 127. It selects the false branch without aborting the
script; the diagnostic does not print the number 127. Final status is the last command, or `exit` / `exit N` (N 0..255).
Syntax errors return 2 with the physical line number; bounded expansion/argument,
environment-update, fatal IO-restore or step-limit failures return 2 with a line
number. Script open/read errors return 127. Existing lookup/exec diagnostics and
127/126 status mappings are retained. Single-command `-c` still rejects `exit N`;
the new exit operand is script-specific.

Variable and argument expansion is specific to script mode (including AUTOEXEC.SH).
Interactive `echo $?` prints the literal `$?`; interactive and `-c` mode do not
perform script variable expansion.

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
ordinary command names are still looked up externally; a lookup failure prints
a diagnostic and returns status 127.

Human paths are preserved: backslash before ordinary letters stays a backslash,
including `B:\WORK\HELLO`. Backslash escapes quote/dollar/backslash, and outside
quotes also whitespace/#/*/?. Forward slashes in `cd` paths are normalized to backslashes.
File DOS calls also accept forward-slash paths, including editor save paths.
For program lookup, prefer an explicit drive/root or executable extension when
using `/`; see the [EXEC path limits](LIMITATIONS.md).
There is no general POSIX escape language. External arguments are emitted using
the existing SDK's double-quoted argument convention; literal double quotes in
external argument values are rejected, not silently misencoded. `cd`, `path`,
and `set` accept at most one decoded argument in script mode. Echo accepts its
ordinary decoded arguments and optional `-n`, with no second expansion. No external
argv/path changes occur in interactive or `-c` mode.

Build and selected tests are provided by the root Makefile (`make`, `make test`).

Explicit scripts execute in their SHELL process: cd and environment changes affect its later
commands and child processes, and do not intentionally update the caller shell. AUTOEXEC.SH is the exception
described above: it runs in the interactive shell itself.
Nested scripts can be invoked explicitly with SHELL; each new process has its own
script/argv buffer and inherited environment copy. Script text is fully loaded
and its descriptor closed before commands run, leaving fd0 available for child
stdin. Redirection is not supported. Standard descriptors are saved and restored
around external execution.

`ls`, including bare `ls`, always executes the external `A:\BIN\LS.X` through
normal program lookup; there is no built-in listing command. `ls BIN` and
`ls -lF BIN` list that directory. The supplied original LS.X accepts multiple
file/directory operands and DOS wildcard patterns. Options precede operands:

| Option | Meaning |
| --- | --- |
| `-a` / `-A` | Include hidden/system/dot names, with / without `.` and `..` |
| `-l` | DOS directory/read/write attributes, size and modification date/time |
| `-F` | Append `/` to directories and `*` to `.X`/`.R` executables |
| `-d` | List directory operands themselves |
| `-r` | Reverse sorting |
| `-R` | Recurse into subdirectories |
| `-h` | Rounded K/M/G sizes with `-l` |
| `-t` / `-S` | Sort newest first / largest first; the last of these wins |
| `-1` | One entry per line, already the default |
| `--` / `--help` | End options / show usage |

Short options can be combined, as in `-lF`. Default sorting is by name,
case-insensitive for ASCII; default listing omits hidden/system/dot entries.
Long format does not invent Unix owners or permissions. Paths are limited to
255 bytes, collections to 8192 entries and recursion to 16 levels.
CAT.X accepts `cat [-n] [--] [FILE ...]`; no file or `-` reads standard input.
Use `vim FILE` for the bundled editor. These tools use their own arguments;
SHELL forwards them in interactive, `-c` and script modes.

For adding BIN tools and general startup files, see [tool-disk recipes](XDF-GUIDE.md).
Japanese input and its configuration are covered in the [Canna guide](canna.md).


<a id="recovery-monitor"></a>

## Recovery monitor: Fuman68k>

When SHELL.X or the startup application exits, Fuman enters the kernel's
`Fuman68k>` recovery monitor. This is separate from SHELL.X and its script
interpreter. It provides these commands:

| Command | Action |
| --- | --- |
| `HELP` | Show the monitor's command list |
| `VER` | Show the Fuman version |
| `RUN [NAME]` (`R` is an alias) | With no name, rerun the disk's configured startup program; with a name, load a supported root-directory `.X` or `.R` program |
| `NAME.X` or `NAME.R` | Load that root-directory program; omitting the extension selects `.X` |
| `DIR [PATTERN]` | List the current directory or matching files, with sizes or directory markers |
| `TYPE NAME` | Display a file's contents |
| `CD [PATH]` (`CHDIR` is an alias) | Change the current directory, or display it when no path is given |
| `SET [NAME[=VALUE]]` | List the monitor environment, inspect a variable, or assign it; an empty value removes it |

Use short **8.3 program names** for recovery launches. `RUN` and bare executable
names search only the root directory of the boot volume, even after `CD`.
They do not perform PATH lookup, accept drive prefixes or subdirectory paths,
or pass application arguments. For example, `BIN\CANNA.X` is not a monitor
launch command. The broader DOS/SHELL pathname rules above do not apply to
monitor launches. `DIR`, `TYPE` and `CD` do accept their supported file paths.

Launching a program reinitializes the console and clears previous output;
when it exits, its status is printed and the monitor prompt returns. This is
not SHELL.X's ordinary child-process workflow. Use a SHELL-based disk for
normal interactive commands and scripts.

Monitor command words are case-insensitive; environment variable names used by
`SET` remain case-sensitive. Input is limited to 63 bytes and does not provide
shell-style quoting, variable expansion or script syntax. `SET` operates on the
monitor's environment for subsequent root-program launches, separately from a
running SHELL process's copied environment.

## File-management commands

The minimum disk also includes external `cp`, `mv`, `rm`, `mkdir` and `rmdir`.

```text
mkdir WORK
cp BIN/VIM.RC WORK/CONFIG.RC
mv WORK/CONFIG.RC WORK/SAVED.RC
rm WORK/SAVED.RC
rmdir WORK
```

`cp SOURCE DESTINATION` copies one regular file; `mv SOURCE DESTINATION` renames
one file or directory on the same drive. Give an explicit destination name,
not an existing directory. Existing destinations are never overwritten. A copy
failure attempts to remove the incomplete new file and reports cleanup errors.
Cross-drive moves, recursive copying and timestamp preservation are unsupported.
`rm`, `mkdir` and `rmdir` accept multiple paths; `rm` deletes files only and
`rmdir` removes empty directories only. Wildcards and recursive deletion are not
supported. `--help` shows usage; `--` allows a path beginning with `-`.
All commands report errors in English and return a nonzero status on failure.
