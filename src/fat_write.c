#include "fat_write.h"
static int bounds(unsigned long bytes, unsigned long limit)
{
    return limit >= 2 && limit < 1280 && limit + limit / 2 + 1 < bytes;
}
int fat12_store(unsigned char *fat, unsigned long bytes, unsigned long limit,
                unsigned short cluster, unsigned short value)
{
    unsigned long off;
    unsigned short pair;
    if (!fat || !bounds(bytes, limit) || cluster < 2 || cluster > limit ||
        !(!value || (value >= 2 && value <= limit) ||
          (value >= 0xff8 && value <= 0xfff))) return FAT_CHANGE_INVALID;
    off = cluster + cluster / 2;
    pair = fat_le16(fat + off);
    if (cluster & 1) pair = (unsigned short)((pair & 15) | (value << 4));
    else pair = (unsigned short)((pair & 0xf000) | value);
    fat[off] = (unsigned char)pair;
    fat[off + 1] = (unsigned char)(pair >> 8);
    return 0;
}
int fat12_reserve_from(unsigned char *fat, unsigned long bytes, unsigned long limit,
                  unsigned long count, unsigned short tail, unsigned short start, unsigned short *first)
{
    unsigned long i, available = 0;
    unsigned short head = 0, previous = tail, c;
    if (!fat || !first || !bounds(bytes, limit) || !count || count > limit - 1)
        return FAT_CHANGE_INVALID;
    if (tail && (tail < 2 || tail > limit || fat12_next(fat, tail) < 0xff8))
        return FAT_CHANGE_CHAIN;
    /* Preflight before changing any byte, including the old tail. */
    for (i = 2; i <= limit; ++i) if (!fat12_next(fat, (unsigned short)i)) ++available;
    if (available < count) return FAT_CHANGE_FULL;
    c = start >= 2 && start <= limit ? start : 2;
    for (i = 0; i < limit - 1 && count; ++i) {
        if (!fat12_next(fat, c)) {
            if (!head) head = c;
            fat12_store(fat, bytes, limit, c, 0xfff);
            if (previous) fat12_store(fat, bytes, limit, previous, c);
            previous = c; --count;
        }
        c = c == limit ? 2 : (unsigned short)(c + 1);
    }
    *first = head;
    return 0;
}
int fat12_reserve(unsigned char *fat, unsigned long bytes, unsigned long limit,
    unsigned long count, unsigned short tail, unsigned short *first)
{
    return fat12_reserve_from(fat, bytes, limit, count, tail, 2, first);
}
int fat12_release(unsigned char *fat, unsigned long bytes, unsigned long limit,
                  unsigned short first)
{
    unsigned char seen[160];
    unsigned short c = first, next;
    unsigned i;
    if (!fat || !bounds(bytes, limit)) return FAT_CHANGE_INVALID;
    if (!first) return 0;
    for (i = 0; i < sizeof(seen); ++i) seen[i] = 0;
    /* Validate entire chain first: never partly free a malformed chain. */
    for (;;) {
        if (c < 2 || c > limit || (seen[c >> 3] & (1U << (c & 7))))
            return FAT_CHANGE_CHAIN;
        seen[c >> 3] |= (unsigned char)(1U << (c & 7));
        next = fat12_next(fat, c);
        if (next >= 0xff8) break;
        c = next;
    }
    c = first;
    do {
        next = fat12_next(fat, c);
        fat12_store(fat, bytes, limit, c, 0);
        c = next;
    } while (c < 0xff8);
    return 0;
}
int fat12_shorten(unsigned char *fat, unsigned long bytes, unsigned long limit,
                  unsigned short first, unsigned long keep)
{
    unsigned long count = 0, i;
    unsigned short c = first, removed;
    if (!fat || !bounds(bytes, limit)) return FAT_CHANGE_INVALID;
    if (!first) return keep ? FAT_CHANGE_CHAIN : 0;
    /* Full preflight: a removed suffix must not cycle back into the prefix. */
    for (;;) {
        if (c < 2 || c > limit || ++count > limit - 1) return FAT_CHANGE_CHAIN;
        c = fat12_next(fat, c);
        if (c >= 0xff8) break;
    }
    if (keep > count) return FAT_CHANGE_CHAIN;
    if (keep == count) return 0;
    if (!keep) return fat12_release(fat, bytes, limit, first);
    c = first;
    for (i = 1; i < keep; ++i) c = fat12_next(fat, c);
    removed = fat12_next(fat, c);
    fat12_store(fat, bytes, limit, c, 0xfff);
    return fat12_release(fat, bytes, limit, removed);
}
static void copy(unsigned char *out, const unsigned char *in, unsigned long n)
{
    unsigned long i;
    for (i = 0; i < n; ++i) out[i] = in[i];
}
static int different(const unsigned char *a, const unsigned char *b, unsigned long n)
{
    unsigned long i;
    for (i = 0; i < n; ++i) if (a[i] != b[i]) return 1;
    return 0;
}
/* Caller-owned buffers may not overlap, even by one byte. */
static int overlap(const unsigned char *a, const unsigned char *b, unsigned long n)
{
    unsigned long x = (unsigned long)a, y = (unsigned long)b;
    return x < y ? y - x < n : x - y < n;
}
void fat_writer_init(struct fat_writer *v)
{
    v->ready = v->locked = v->last_io = 0;
}
static int journal_cluster(struct fat_writer *v, const unsigned char *boot,
    const unsigned char *root, unsigned short *result)
{
    static const char oem[] = "FUMAN68K", name[] = "FUMANJNLSYS";
    unsigned char sector[1024];
    unsigned i, j;
    unsigned short found = 0;
    *result = 0;
    for (i = 0; i < 8; ++i) if (boot[2 + i] != (unsigned char)oem[i]) return 0;
    for (i = 0; i < v->layout.root_entries; ++i) {
        const unsigned char *e;
        if (root) e = root + i * 32;
        else {
            if (!(i & 31)) {
                v->last_io = v->read(v->layout.root_lba + i / 32, 1, sector);
                if (v->last_io < 0) return FAT_CHANGE_IO;
            }
            e = sector + (i & 31) * 32;
        }
        if (!e[0]) break;
        if (e[0] == 0xe5) continue;
        for (j = 0; j < 11 && e[j] == (unsigned char)name[j]; ++j) {}
        if (j != 11) continue;
        if (found || e[11] != 7 || e[28] || e[29] != 4 || e[30] || e[31])
            return FAT_CHANGE_JOURNAL;
        found = fat_le16(e + 26);
        if (found < 2 || found > v->layout.cluster_limit ||
            fat12_next(v->current, found) < 0xff8) return FAT_CHANGE_JOURNAL;
    }
    if (!found) return 0;
    v->last_io = v->read(v->layout.data_lba + found - 2, 1, sector);
    if (v->last_io < 0) return FAT_CHANGE_IO;
    if (fat_journal_decode(sector, 0) != FAT_JOURNAL_CLEAN) return FAT_CHANGE_JOURNAL;
    *result = found;
    return 0;
}
int fat_writer_mount_cached(struct fat_writer *v, const unsigned char *boot,
    unsigned char *current, unsigned char *mirror, unsigned char *work,
    int (*read)(unsigned long, unsigned long, unsigned char *),
    int (*write)(unsigned long, unsigned long, const unsigned char *),
    const unsigned char *root)
{
    unsigned long i, bytes;
    unsigned short journal;
    int status;
    if (v->locked) return FAT_CHANGE_LOCKED;
    v->ready = 0;
    v->last_io = 0;
    if (!boot || !current || !mirror || !work || current == mirror ||
        current == work || mirror == work || !read || !write ||
        !fat12_layout_read(boot, &v->layout)) return FAT_CHANGE_INVALID;
    bytes = (unsigned long)v->layout.fat_sectors * 1024;
    if (overlap(current, mirror, bytes) || overlap(current, work, bytes) ||
        overlap(mirror, work, bytes)) return FAT_CHANGE_INVALID;
    for (i = 0; i < v->layout.fat_sectors; ++i) {
        v->last_io = read(v->layout.fat_lba + i, 1, current + i * 1024);
        if (v->last_io < 0) return FAT_CHANGE_IO;
        v->last_io = read(v->layout.fat_lba + v->layout.fat_sectors + i, 1, mirror + i * 1024);
        if (v->last_io < 0) return FAT_CHANGE_IO;
    }
    if (current[0] != boot[21] || current[1] != 0xff || current[2] != 0xff)
        return FAT_CHANGE_INVALID;
    v->current = current; v->mirror = mirror; v->work = work;
    v->read = read; v->write = write;
    status = journal_cluster(v, boot, root, &journal);
    if (status) return status;
    if (!journal && different(current, mirror, bytes)) return FAT_CHANGE_MISMATCH;
    v->ready = 1 | ((unsigned)journal << 8);
    return 0;
}
int fat_writer_mount(struct fat_writer *v, const unsigned char *boot,
    unsigned char *current, unsigned char *mirror, unsigned char *work,
    int (*read)(unsigned long, unsigned long, unsigned char *),
    int (*write)(unsigned long, unsigned long, const unsigned char *))
{
    return fat_writer_mount_cached(v, boot, current, mirror, work, read, write, 0);
}
static int lock_error(struct fat_writer *v, int status)
{
    v->ready = 0; v->locked = 1;
    return status;
}
static int commit(struct fat_writer *v)
{
    unsigned char record[1024];
    unsigned long s, replica, bytes = (unsigned long)v->layout.fat_sectors * 1024;
    unsigned short journal = (unsigned short)(((unsigned)v->ready >> 8) & 0x7ffU);
    unsigned generation = 0;
    if (!different(v->current, v->work, bytes) && !different(v->mirror, v->work, bytes)) return 0;
    if (journal) {
        if (fat12_next(v->current, journal) < 0xff8 || fat12_next(v->work, journal) < 0xff8)
            return lock_error(v, FAT_CHANGE_JOURNAL);
        v->last_io = v->read(v->layout.data_lba + journal - 2, 1, record);
        if (v->last_io < 0) return lock_error(v, FAT_CHANGE_IO);
        if (fat_journal_decode(record, &generation) != FAT_JOURNAL_CLEAN)
            return lock_error(v, FAT_CHANGE_JOURNAL);
        fat_journal_set(record, FAT_JOURNAL_DIRTY, generation);
        v->last_io = v->write(v->layout.data_lba + journal - 2, 1, record);
        if (v->last_io) return lock_error(v, FAT_CHANGE_IO);
    }
    /* A normal Human primary can differ from its backup. Compare each copy
     * against work independently, including untouched primary sectors. */
    for (replica = 0; replica < 2; ++replica) {
        unsigned long base = v->layout.fat_lba + (replica ? 0 : v->layout.fat_sectors);
        const unsigned char *previous = replica ? v->current : v->mirror;
        for (s = 0; s < v->layout.fat_sectors; ++s) {
            if (!different(previous + s * 1024, v->work + s * 1024, 1024)) continue;
            v->last_io = v->write(base + s, 1, v->work + s * 1024);
            if (v->last_io) return lock_error(v, FAT_CHANGE_IO);
        }
    }
    if (journal) {
        fat_journal_set(record, FAT_JOURNAL_CLEAN, generation + 1U);
        v->last_io = v->write(v->layout.data_lba + journal - 2, 1, record);
        if (v->last_io) return lock_error(v, FAT_CHANGE_IO);
    }
    copy(v->current, v->work, bytes); copy(v->mirror, v->work, bytes);
    return 0;
}
#define ALLOCATION_HINT_ENABLED 2U
#define ALLOCATION_HINT_MASK 0x7ff00000U
void fat_writer_enable_hint(struct fat_writer *v)
{
    unsigned ready = (unsigned)v->ready;
    if (!(ready & 1U) || v->locked || (ready & ALLOCATION_HINT_ENABLED)) return;
    v->ready = (int)((ready & ~ALLOCATION_HINT_MASK) | ALLOCATION_HINT_ENABLED | (2U << 20));
}
void fat_writer_enable_recreate_release(struct fat_writer *v)
{
    if ((v->ready & 1) && !v->locked) v->ready |= 4;
}
void fat_writer_enable_create_residue(struct fat_writer *v)
{
    if ((v->ready & 1) && !v->locked) v->ready |= 8;
}
void fat_writer_enable_growth_residue(struct fat_writer *v)
{
    if ((v->ready & 1) && !v->locked) v->ready |= 16;
}


unsigned short fat_writer_allocation_hint(const struct fat_writer *v)
{
    unsigned ready = (unsigned)v->ready;
    unsigned short hint = (unsigned short)((ready >> 20) & 0x7ffU);
    return (ready & ALLOCATION_HINT_ENABLED) && hint >= 2 && hint <= v->layout.cluster_limit ? hint : 2;
}
unsigned short fat_writer_next_free(const struct fat_writer *v)
{
    unsigned long i, limit = v->layout.cluster_limit;
    unsigned short c;
    if (v->locked || !(v->ready & 1) || !v->current ||
        !bounds((unsigned long)v->layout.fat_sectors * 1024, limit)) return 0;
    c = fat_writer_allocation_hint(v);
    for (i = 0; i < limit - 1; ++i) {
        if (!fat12_next(v->current, c)) return c;
        c = c == limit ? 2 : (unsigned short)(c + 1);
    }
    return 0;
}
void fat_writer_restore_hint(struct fat_writer *v, unsigned short hint)
{
    unsigned ready = (unsigned)v->ready;
    if (!(ready & 1U) || v->locked || !(ready & ALLOCATION_HINT_ENABLED) ||
        hint < 2 || hint > v->layout.cluster_limit) return;
    v->ready = (int)((ready & ~ALLOCATION_HINT_MASK) | ((unsigned)hint << 20));
}
static void allocated_hint(struct fat_writer *v, unsigned short head, unsigned long count)
{
    if (!((unsigned)v->ready & ALLOCATION_HINT_ENABLED)) return;
    while (--count) head = fat12_next(v->current, head);
    fat_writer_restore_hint(v, head);
}
int fat_writer_reserve_memory(struct fat_writer *v, unsigned long count,
    unsigned short tail, unsigned short *first)
{
    int status;
    if (v->locked || !(v->ready & 1)) return FAT_CHANGE_LOCKED;
    status = fat12_reserve_from(v->current, (unsigned long)v->layout.fat_sectors * 1024,
        v->layout.cluster_limit, count, tail, fat_writer_allocation_hint(v), first);
    if (!status) allocated_hint(v, *first, count);
    return status;
}
int fat_writer_reserve(struct fat_writer *v, unsigned long count,
                       unsigned short tail, unsigned short *first)
{
    unsigned short head;
    unsigned long bytes;
    int status;
    if (v->locked || !(v->ready & 1)) return FAT_CHANGE_LOCKED;
    if (!first) return FAT_CHANGE_INVALID;
    bytes = (unsigned long)v->layout.fat_sectors * 1024;
    copy(v->work, v->current, bytes);
    status = fat12_reserve_from(v->work, bytes, v->layout.cluster_limit, count, tail,
                                fat_writer_allocation_hint(v), &head);
    if (status) return status;
    status = commit(v);
    if (!status) { allocated_hint(v, head, count); *first = head; }
    return status;
}
int fat_writer_release(struct fat_writer *v, unsigned short first)
{
    unsigned long bytes;
    int status;
    if (v->locked || !(v->ready & 1)) return FAT_CHANGE_LOCKED;
    bytes = (unsigned long)v->layout.fat_sectors * 1024;
    copy(v->work, v->current, bytes);
    status = fat12_release(v->work, bytes, v->layout.cluster_limit, first);
    return status ? status : commit(v);
}

int fat_writer_shorten(struct fat_writer *v, unsigned short first, unsigned long keep)
{
    unsigned long bytes;
    int status;
    if (v->locked || !(v->ready & 1)) return FAT_CHANGE_LOCKED;
    bytes = (unsigned long)v->layout.fat_sectors * 1024;
    copy(v->work, v->current, bytes);
    status = fat12_shorten(v->work, bytes, v->layout.cluster_limit, first, keep);
    return status ? status : commit(v);
}
