/* Fuman-specific FF22 extension; native big-endian, four-byte alignment. */
#ifndef FUMAN_FEP_BRIDGE_H
#define FUMAN_FEP_BRIDGE_H
#include <stdint.h>
#define FEP_MAGIC 0x46504531UL
#define FEP_VERSION 2U
#define FEP_RAW_CAPACITY 64U
#define FEP_COMMIT_CAPACITY 2048U
#define FEP_ATTACH 1U
#define FEP_QUERY 2U
#define FEP_DETACH 3U
#define FEP_RENDER 4U
#define FEP_STOP 5U
struct fep_request {
    uint32_t version,operation,shared_address,shared_bytes,service_task,value;
} __attribute__((aligned(4)));
struct fep_event { uint32_t generation,key,modifiers; } __attribute__((aligned(4)));
struct fep_shared {
    uint32_t magic,version,bytes,service_task;
    volatile uint32_t owner,generation,enabled,composing;
    volatile uint32_t stop_requested;
    volatile uint32_t raw_read,raw_write,commit_read,commit_write;
    struct fep_event raw[FEP_RAW_CAPACITY];
    unsigned char commit[FEP_COMMIT_CAPACITY];
} __attribute__((aligned(4)));
/* STOP discards pending input and requests worker-side finalization. QUERY
 * remains installed with value=1 while stopping. DETACH is worker-only after
 * STOP; controllers must also wait for GET_PR(task) disappearance (reap).
 * Remove only at an empty input boundary: pending Shift-JIS bytes may be dropped.
 * RENDER uses shared_address=text, shared_bytes=NUL-inclusive size 1..65,
 * service_task=0 OFF/1 Hiragana/2 Kanji, value=current generation.
 * Only the registered worker may render; stale generations never touch UI.
 * Kernel writes owner/generation/raw_write/commit_read. Worker writes remaining
 * mutable fields. Publish payload before index, and recheck generation before
 * publication. Counters wrap modulo 2^32; occupancy must never exceed capacity.
 * No DOS call or task yield is permitted during a queue publication. */
/* HELP is reserved while the optional FEP is attached. It works on hosts
 * that cannot forward Control. Ctrl+Space is either a Space-scan NUL or
 * Space with B_SFTSNS CTRL (bit1). Plain Space/Yen/Right never toggle. */
static inline int fep_toggle_key(unsigned raw,unsigned modifiers)
{return raw==0x0e1cU || raw==0x5400U || raw==0x3500U ||
        (raw==0x3520U && (modifiers&2U));}
int dos_fep_control(const unsigned char *args);
int fep_bridge_attached(void);
void fep_bridge_foreground(unsigned process);
int fep_bridge_pop(unsigned process);
int fep_bridge_push(unsigned process,unsigned key,unsigned modifiers);
int fep_bridge_space(unsigned process);
void fep_bridge_finish(unsigned process,int keep);
void fep_bridge_flush(unsigned process);
#endif
