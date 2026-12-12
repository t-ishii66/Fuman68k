/* Independently authored deferred data-sector primitive, one volume per cache.
 * No metadata policy, allocation, or DOS error translation. The default is
 * dirty-only without eviction; opt-in LRU also retains clean READ pages.
 * The caller must flush before media replacement; init explicitly discards state.
 */
#ifndef FUMAN_SECTOR_WRITEBACK_H
#define FUMAN_SECTOR_WRITEBACK_H
#define SECTOR_WRITEBACK_BYTES 1024U
#define SECTOR_WRITEBACK_FULL (-1)
#define SECTOR_WRITEBACK_IO (-2)
#define SECTOR_WRITEBACK_INVALID (-3)
struct sector_writeback_slot {
    unsigned long lba;
    /* Keep provider-facing sector buffers even-aligned on MC68000. */
    unsigned char bytes[SECTOR_WRITEBACK_BYTES] __attribute__((aligned(4)));
    unsigned char dirty, valid;
    unsigned short rank;
};
typedef char sector_writeback_buffer_even[
    (__builtin_offsetof(struct sector_writeback_slot, bytes) & 3) ? -1 : 1];
struct sector_writeback {
    struct sector_writeback_slot *slots;
    unsigned capacity;
    unsigned long sectors;
    int failed;
    unsigned lru;
    unsigned prefetch_span;
    unsigned char *prefetch;
    int (*read)(unsigned long, unsigned long, unsigned char *);
    int (*write)(unsigned long, unsigned long, const unsigned char *);
};
typedef char sector_writeback_slot_align4[__alignof__(struct sector_writeback_slot)>=4?1:-1];
#ifdef __m68k__
typedef char sector_writeback_slot_size_unchanged[sizeof(struct sector_writeback_slot)==1032?1:-1];
#endif
void sector_writeback_init(struct sector_writeback *cache,
    struct sector_writeback_slot *slots, unsigned capacity, unsigned long sectors,
    int (*read)(unsigned long, unsigned long, unsigned char *),
    int (*write)(unsigned long, unsigned long, const unsigned char *));
/* Enable only on a freshly initialized empty cache. Clean READ pages participate. */
void sector_writeback_enable_lru(struct sector_writeback *cache);
/* Optional clean read-ahead. Scratch holds span*1024 bytes; span is 2, 4 or 8.
 * Read the requested sector first. Speculative failures never hide its error,
 * publish partial data, evict dirty pages, or cause physical writes. */
void sector_writeback_enable_prefetch(struct sector_writeback *cache,
    unsigned char *scratch, unsigned span);
/* Call after a successful direct physical write to maintain coherence,
 * including replacement of an older dirty page in the default policy. */
void sector_writeback_cohere(struct sector_writeback *cache, unsigned long lba,
    unsigned long count, const unsigned char *bytes);
int sector_writeback_stage(struct sector_writeback *cache, unsigned long lba,
    const unsigned char *bytes);
int sector_writeback_read(struct sector_writeback *cache, unsigned long lba,
    unsigned char *bytes);
/* Successful preceding slots are clean; failed and subsequent slots stay dirty.
 * Any physical I/O failure latches the cache until explicit reinitialization.
 */
int sector_writeback_flush(struct sector_writeback *cache);
#endif
