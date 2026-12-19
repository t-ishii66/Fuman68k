/* Original Fuman terminal transport. No new public Human68k DOS number.
 * FF22 extension envelope: FXT_MAGIC.l, request_address.l (native big endian).
 * A caller must dispatch the magic before calling dos_terminal_control(). */
#ifndef FUMAN_TERMINAL_BRIDGE_H
#define FUMAN_TERMINAL_BRIDGE_H
#include <stdint.h>
#define FXT_MAGIC 0x46585431UL
#define FXT_VERSION 1U
#define FXT_ENDPOINTS 4U
#define FXT_PROCESS_BINDINGS 32U
#define FXT_INPUT_BYTES 256U
#define FXT_OUTPUT_BYTES 2048U
#define FXT_ATTACH 1U
#define FXT_QUERY 2U
#define FXT_DETACH 3U
#define FXT_CREATE 4U
#define FXT_CLOSE 5U
#define FXT_BIND_PROCESS 6U
#define FXT_UNBIND_PROCESS 7U
#define FXT_BIND_TASK 8U
#define FXT_UNBIND_TASK 9U
#define FXT_SIGNAL_TASK 10U
#define FXT_UNBOUND (-1)
#define FXT_INVALID (-2)
#define FXT_FULL (-3)
#define FXT_EMPTY (-4)
#define FXT_CLOSED (-5)
#define FXT_BUSY (-6)
struct terminal_request {
    uint32_t version,operation,shared_address,shared_bytes;
    uint32_t server_task,session,generation,target;
} __attribute__((aligned(4)));
struct terminal_endpoint {
    volatile uint32_t generation,active,owner;
    volatile uint32_t input_read,input_write,output_read,output_write;
    unsigned char input[FXT_INPUT_BYTES],output[FXT_OUTPUT_BYTES];
} __attribute__((aligned(4)));
struct terminal_shared {
    uint32_t magic,version,bytes;
    volatile uint32_t epoch,server_process,server_task;
    struct terminal_endpoint endpoint[FXT_ENDPOINTS];
} __attribute__((aligned(4)));
/* ATTACH takes an owner-resident shared allocation and server_task. Task zero
 * is allowed for a main-process server; nonzero tasks must belong to it.
 * QUERY is unrestricted: return 1 attached / 0 detached and publish channel
 * address/size, server task, endpoint limit (session), epoch and PID (target).
 * Other operations require the server PID. Its owned worker tasks may call them.
 * CREATE takes session=0 (first free) or 1..4 and target=controller PID (0 means
 * server PID); returns the allocated session and fresh generation. CLOSE and
 * BIND require that exact pair. BIND_PROCESS target=live process MCB/PSP address;
 * BIND_TASK target=server-owned worker ID 1..TASK_LIMIT-1. Main GUI task is not
 * implicitly bound. UNBIND takes target and removes that explicit binding.
 * SIGNAL_TASK takes the bound session/generation and worker target; it wakes
 * only a terminal I/O wait, preserving explicit DOS sleeps and suspension.
 * Servers publishing shared queues directly must signal after input delivery
 * or output consumption. Input has a one-second fallback recheck; output uses
 * a short fallback for older producers.
 * Child EXEC on a bound worker inherits via current-task fallback. Explicit
 * process bindings take precedence. finish()/task_release() must be wired into
 * lifecycle cleanup; raw task-ID reuse without task_release() is unsupported.
 * CLOSE invalidates an endpoint; old bindings remain CLOSED tombstones until
 * finish/release/UNBIND so a surviving client never falls back to physical I/O.
 * DETACH is BUSY while any binding remains. Channel memory must stay resident
 * until detach succeeds. The kernel retains only routing metadata, not cells.
 * Queues are single-producer/single-consumer, payload before index publication.
 * Kernel consumes input / produces output; server does the reverse. Counter
 * occupancy is modulo 2^32 and must not exceed capacity. No yield, DOS/file call,
 * or user callback may occur inside publication. Use the server helpers to
 * obtain the same all-or-nothing full-queue behavior as client output.
 * This transport does not isolate CWD, descriptors, IOCS or FEP contexts. */
int dos_terminal_control(const unsigned char *args);
/* Bound means routing exists, including a CLOSED tombstone. Only UNBOUND may
 * use physical console fallback. Empty input and full output are distinct. */
int terminal_bridge_bound(unsigned process);
int terminal_bridge_read(unsigned process,unsigned char *out,unsigned count);
int terminal_bridge_write(unsigned process,const unsigned char *data,unsigned count);
int terminal_bridge_get(unsigned process);
int terminal_bridge_peek(unsigned process);
void terminal_bridge_flush(unsigned process);
int terminal_bridge_server_input(unsigned session,unsigned generation,const unsigned char *data,unsigned count);
int terminal_bridge_server_output(unsigned session,unsigned generation,unsigned char *out,unsigned count);
int terminal_bridge_inherit(unsigned parent,unsigned child);
void terminal_bridge_finish(unsigned process,int keep);
void terminal_bridge_task_release(unsigned task);
#endif
