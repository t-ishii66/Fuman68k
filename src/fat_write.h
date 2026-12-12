/* Original FAT12 mutation layer. Internal errors, not Human68k DOS codes. */
#ifndef FUMAN_FAT_WRITE_H
#define FUMAN_FAT_WRITE_H
#include "fat12.h"
#include "fat_journal.h"
enum fat_change_result {
    FAT_CHANGE_OK = 0, FAT_CHANGE_INVALID = -1, FAT_CHANGE_FULL = -2,
    FAT_CHANGE_CHAIN = -3, FAT_CHANGE_IO = -4, FAT_CHANGE_MISMATCH = -5,
    FAT_CHANGE_LOCKED = -6, FAT_CHANGE_JOURNAL = -7
};
/* Buffers must have room for layout.fat_sectors * 1024 bytes. */
int fat12_store(unsigned char *fat, unsigned long bytes, unsigned long limit,
                unsigned short cluster, unsigned short value);
int fat12_reserve(unsigned char *fat, unsigned long bytes, unsigned long limit,
                  unsigned long count, unsigned short tail, unsigned short *first);
/* Inclusive start with one bounded wrap; same preflight/atomic-FAT contract. */
int fat12_reserve_from(unsigned char *fat, unsigned long bytes, unsigned long limit,
    unsigned long count, unsigned short tail, unsigned short start, unsigned short *first);
int fat12_release(unsigned char *fat, unsigned long bytes, unsigned long limit,
                  unsigned short first);
/* Retain a validated prefix; keep==0 releases the entire chain. */
int fat12_shorten(unsigned char *fat, unsigned long bytes, unsigned long limit,
                  unsigned short first, unsigned long keep);
struct fat_writer {
    struct fat12_layout layout;
    unsigned char *current, *mirror, *work;
    int (*read)(unsigned long, unsigned long, unsigned char *);
    int (*write)(unsigned long, unsigned long, const unsigned char *);
    /* ready bit0: mounted; bit1: allocation hint; bit2: closed re-CREATE release-first;
     * bit3: preserve newly CREATEd regular-file sector;
     * bit4: preserve regular WRITE growth/spare sectors; bits8..18:
     * journal cluster (zero=legacy); bits20..30: last allocated cluster.
     * Keep this low-memory structure and following session fields unchanged. */
    int ready, locked, last_io;
};
/* Init only at a new mount/lifetime, never to bypass a failed update. */
void fat_writer_init(struct fat_writer *v);
/* Distinct buffers; legacy mount rejects differing FAT copies. A valid clean
 * marker on own media permits a stale backup, with the primary authoritative.
 * A locked instance cannot remount. Discard stale FS caches before new mount. */
int fat_writer_mount(struct fat_writer *v, const unsigned char *boot,
    unsigned char *current, unsigned char *mirror, unsigned char *work,
    int (*read)(unsigned long, unsigned long, unsigned char *),
    int (*write)(unsigned long, unsigned long, const unsigned char *));
/* Same mount with the FS root cache, avoiding duplicate directory disk reads. */
int fat_writer_mount_cached(struct fat_writer *v, const unsigned char *boot,
    unsigned char *current, unsigned char *mirror, unsigned char *work,
    int (*read)(unsigned long, unsigned long, unsigned char *),
    int (*write)(unsigned long, unsigned long, const unsigned char *),
    const unsigned char *root);
int fat_writer_reserve(struct fat_writer *v, unsigned long count,
                       unsigned short tail, unsigned short *first);
/* Opt-in policy, enabled only on a mounted writer. Release keeps the hint. */
void fat_writer_enable_hint(struct fat_writer *v);
void fat_writer_enable_recreate_release(struct fat_writer *v);
static inline int fat_writer_recreate_release_enabled(const struct fat_writer *v)
{ return (v->ready & 5) == 5 && !v->locked; }
void fat_writer_enable_create_residue(struct fat_writer *v);
static inline int fat_writer_create_residue_enabled(const struct fat_writer *v)
{ return (v->ready & 9) == 9 && !v->locked; }
void fat_writer_enable_growth_residue(struct fat_writer *v);
static inline int fat_writer_growth_residue_enabled(const struct fat_writer *v)
{ return (v->ready & 17) == 17 && !v->locked; }
unsigned short fat_writer_allocation_hint(const struct fat_writer *v);
unsigned short fat_writer_next_free(const struct fat_writer *v);
void fat_writer_restore_hint(struct fat_writer *v, unsigned short hint);
/* Pending ledger only: stage in current without physical FAT/journal writes. */
int fat_writer_reserve_memory(struct fat_writer *v, unsigned long count,
    unsigned short tail, unsigned short *first);
int fat_writer_release(struct fat_writer *v, unsigned short first);
int fat_writer_shorten(struct fat_writer *v, unsigned short first, unsigned long keep);
#endif
