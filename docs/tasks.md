# Background task DOS services

[日本語](tasks.ja.md)

Fuman68k provides a bounded implementation of the Human68k background-task
interface. It is a development feature, not a Unix process model or a guarantee
that every Human68k resident program is compatible. Use disposable disk images.

## Enable task scheduling

Place this line in the boot drive's root `CONFIG.SYS`:

```ini
PROCESS=8 2 1
```

The three values are the number of task slots including main task 0 (2–32),
the main task's scheduling count (2–255), and the scheduling interval in
milliseconds (1–100). All three values are required. Without PROCESS, background
execution is disabled; existing single-foreground operation is retained.

The scheduler reserves the public IOCS timer-D service. If it is already in use,
PROCESS initialization reports an error and scheduling stays disabled. Programs
must not reprogram this timer while PROCESS is active. The internal clock has
1 ms resolution. A task's count is decremented at the configured scheduling
interval; its count expires before another ready task is selected.

## DOS interface

| Call | Numbers | Function |
| --- | --- | --- |
| S_PROCESS | FF7F / FFAF | Assign a sub-memory manager to a registered non-main task. |
| OPEN_PR | FFF8 | Register a task, initial registers/stacks and communication buffer; initially asleep. |
| KILL_PR | FFF9 | Terminate the calling task's process group without returning to it. |
| GET_PR | FFFA | Copy the 116-byte management record; supports ID, name (-1), and current task (-2). |
| SUSPEND_PR | FFFB | Force a task to wait until awakened by SEND_PR. |
| SLEEP_PR | FFFC | Wait for communication or a timeout; zero means no timeout. |
| SEND_PR | FFFD | Copy a command and payload to a receptive task and wake it. |
| TIME_PR | FFFE | Read the millisecond counter. |
| CHANGE_PR | FFFF | Yield execution; its D0 return value is unspecified. |

GET_PR and SUSPEND_PR return the ID error `FFFF00xx` for unregistered
numeric task IDs, where `xx` is the highest configured task ID.
SUSPEND_PR rejects the calling task itself
with `-1` and leaves it runnable.

OPEN_PR accepts USER (`INIT_SR=0`) or supervisor (`INIT_SR=0x2000`) tasks.
Supply separate, even-aligned stacks and at least 6 KiB of supervisor stack.
Names are at most 15 bytes plus NUL. COUNT 0 or 1 is treated as 2; other valid
counts are 2–255. Other initial general registers are zero. The initial sleep
expires after SLEEP_TIME milliseconds; zero waits indefinitely for SEND_PR.

A program registering background tasks must keep its code, stacks, data and
communication buffers resident, normally using KEEPPR. Do not EXIT while its
tasks still depend on them. Close files and restore changed vectors before
KILL_PR; it does not provide general file/vector cleanup. Deleting the live main
process is rejected rather than attempting to resume freed code.

The communication buffer consists of LENGTH.l, DATABUF_ADR.l, COMMAND.w, ID.w.
Set LENGTH to the payload capacity and ID to -1 before accepting a message.
Successful SEND_PR replaces LENGTH with the actual length and writes COMMAND,
ID and the payload. Restore capacity and ID=-1 when ready for another message.
Command FFFB only wakes the recipient and leaves the communication buffer alone.
Other reserved commands remain messages for the recipient to handle.

SLEEP_PR returns -1 on ordinary timeout, the remaining milliseconds on early
wake, or -2 when forced suspension prevented an expired wait from completing
until a later SEND_PR. A message already present before SLEEP_PR causes an
immediate return of the requested time.

## Current limits

- S_PROCESS currently requires the start of a live, caller-owned main-manager
  allocation. Arbitrary subranges, sub-manager-backed source regions and
  replacing an active manager are rejected. The first block begins at START+16.
- S_MALLOC always allocates from the main manager; ordinary allocation uses a
  configured task sub-manager. Shared inherited managers retain their bounds.
- Concurrent synchronous EXEC operations share a bounded pool of eight frames.
  Pool exhaustion returns an allocation error, rather than reusing a live stack.
- Register background tasks from resident applications after boot, not from
  CONFIG.SYS device-driver INIT routines.
- The timer counter wraps from 0x7fffffff to zero. Exact register-snapshot timing
  and version-dependent edge cases have not been certified against all Human68k
  configurations. Reserved GET_PR fields are zero in this implementation.
- Kernel and IOCS execution is not arbitrarily preempted. Console input may
  yield at an explicit no-key safe point. Concurrent interactive line editing
  from multiple tasks is not isolated like separate terminals.

Reference: [SHARP XC20 Programmer's Manual](https://archive.org/details/XC20ProgManual),
PROCESS configuration and the public system/background DOS-call interfaces.
