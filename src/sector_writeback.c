#include "sector_writeback.h"
#include "copy_forward.h"
void sector_writeback_init(struct sector_writeback *c,
    struct sector_writeback_slot *slots, unsigned capacity, unsigned long sectors,
    int (*read)(unsigned long, unsigned long, unsigned char *),
    int (*write)(unsigned long, unsigned long, const unsigned char *))
{
    unsigned i;
    c->slots = slots; c->capacity = capacity; c->sectors = sectors;
    c->read = read; c->write = write; c->failed = 0; c->lru = 0;
    c->prefetch = 0; c->prefetch_span = 0;
    for (i = 0; i < capacity; ++i) {
        slots[i].dirty = slots[i].valid = 0; slots[i].rank = 0;
    }
}
static void copy_sector(unsigned char *to, const unsigned char *from)
{ fuman_copy_forward(to,from,SECTOR_WRITEBACK_BYTES); }
void sector_writeback_enable_lru(struct sector_writeback *c)
{
    c->lru = 1;
}
void sector_writeback_enable_prefetch(struct sector_writeback *c,
    unsigned char *scratch, unsigned span)
{
    if (c->lru && scratch && span >= 2 && span <= 8 && !(span & (span-1))) {
        c->prefetch = scratch; c->prefetch_span = span;
    }
}
static void touch(struct sector_writeback *c, unsigned chosen)
{
    unsigned i, newest = 0;
    struct sector_writeback_slot *slot = &c->slots[chosen];
    for (i = 0; i < c->capacity; ++i) if (i != chosen && c->slots[i].valid) {
        if (slot->valid && c->slots[i].rank > slot->rank) --c->slots[i].rank;
        ++newest;
    }
    slot->valid = 1; slot->rank = (unsigned short)newest;
}
static int select_slot(struct sector_writeback *c, unsigned long lba)
{
    unsigned i, chosen = c->capacity;
    for (i = 0; i < c->capacity; ++i)
        if (c->slots[i].valid && c->slots[i].lba == lba) return (int)i;
    for (i = 0; i < c->capacity; ++i) if (!c->slots[i].valid) return (int)i;
    for (i = 0; i < c->capacity; ++i)
        if (chosen == c->capacity || c->slots[i].rank < c->slots[chosen].rank) chosen = i;
    if (chosen == c->capacity) return SECTOR_WRITEBACK_FULL;
    if (c->slots[chosen].dirty) {
        if (!c->write || c->write(c->slots[chosen].lba, 1, c->slots[chosen].bytes) != 0) {
            c->failed = 1; return SECTOR_WRITEBACK_IO;
        }
        c->slots[chosen].dirty = 0;
    }
    return (int)chosen;
}
/* Read-ahead may replace only clean pages, retaining the requested page. */
static int prefetch_slot(struct sector_writeback *c, unsigned long lba,
    unsigned long requested)
{
    unsigned i, chosen = c->capacity;
    for (i = 0; i < c->capacity; ++i)
        if (c->slots[i].valid && c->slots[i].lba == lba) return -1;
    for (i = 0; i < c->capacity; ++i) {
        struct sector_writeback_slot *s = c->slots + i;
        if (s->dirty || (s->valid && s->lba == requested)) continue;
        if (!s->valid) return (int)i;
        if (chosen == c->capacity || s->rank < c->slots[chosen].rank) chosen = i;
    }
    return chosen == c->capacity ? -1 : (int)chosen;
}
static void prefetch_clean(struct sector_writeback *c, unsigned long lba)
{
    unsigned long count, i;
    if (!c->prefetch || !c->prefetch_span || !c->read || c->capacity < 2) return;
    count = c->prefetch_span - 1 - (lba & (c->prefetch_span-1));
    if (count > c->sectors - lba - 1) count = c->sectors - lba - 1;
    if (count > c->capacity - 1) count = c->capacity - 1;
    if (!count || prefetch_slot(c,lba+1,lba) < 0) return;
    if (c->read(lba+1,count,c->prefetch) < 0) return;
    for (i = 0; i < count; ++i) {
        int slot = prefetch_slot(c,lba+1+i,lba);
        if (slot < 0) continue;
        copy_sector(c->slots[slot].bytes,c->prefetch+i*1024);
        touch(c,(unsigned)slot); c->slots[slot].lba=lba+1+i;
        c->slots[slot].dirty=0;
    }
}
void sector_writeback_cohere(struct sector_writeback *c, unsigned long lba,
    unsigned long count, const unsigned char *bytes)
{
    unsigned i;
    for (i = 0; i < c->capacity; ++i) if ((c->slots[i].valid || c->slots[i].dirty) &&
        c->slots[i].lba >= lba && c->slots[i].lba - lba < count) {
        copy_sector(c->slots[i].bytes, bytes + (c->slots[i].lba - lba) * 1024);
        c->slots[i].dirty = 0;
    }
}
int sector_writeback_stage(struct sector_writeback *c, unsigned long lba,
    const unsigned char *bytes)
{
    unsigned i, chosen = c->capacity;
    if (c->failed) return SECTOR_WRITEBACK_IO;
    if (lba >= c->sectors || !bytes) return SECTOR_WRITEBACK_INVALID;
    if (c->lru) {
        int slot = select_slot(c, lba);
        if (slot < 0) return slot;
        touch(c, (unsigned)slot);
        copy_sector(c->slots[slot].bytes, bytes);
        c->slots[slot].lba = lba; c->slots[slot].dirty = 1;
        return 0;
    }
    for (i = 0; i < c->capacity; ++i) {
        if (c->slots[i].dirty && c->slots[i].lba == lba) {
            chosen = i; break;
        }
        if (!c->slots[i].dirty && chosen == c->capacity) chosen = i;
    }
    if (chosen == c->capacity) return SECTOR_WRITEBACK_FULL;
    copy_sector(c->slots[chosen].bytes, bytes);
    c->slots[chosen].lba = lba; c->slots[chosen].dirty = 1;
    return 0;
}
int sector_writeback_read(struct sector_writeback *c, unsigned long lba,
    unsigned char *bytes)
{
    unsigned i;
    if (c->failed) return SECTOR_WRITEBACK_IO;
    if (lba >= c->sectors || !bytes) return SECTOR_WRITEBACK_INVALID;
    if (c->lru) {
        int slot = select_slot(c, lba);
        unsigned missed;
        if (slot < 0) return slot;
        missed = !c->slots[slot].valid || c->slots[slot].lba != lba;
        if (missed) {
            if (!c->read || c->read(lba, 1, bytes) < 0) {
                c->failed = 1; return SECTOR_WRITEBACK_IO;
            }
            copy_sector(c->slots[slot].bytes, bytes);
        } else copy_sector(bytes, c->slots[slot].bytes);
        touch(c, (unsigned)slot); c->slots[slot].lba = lba;
        if (missed) prefetch_clean(c,lba);
        return 0;
    }
    for (i = 0; i < c->capacity; ++i)
        if (c->slots[i].dirty && c->slots[i].lba == lba) {
            copy_sector(bytes, c->slots[i].bytes); return 0;
        }
    if (!c->read || c->read(lba, 1, bytes) < 0) {
        c->failed = 1; return SECTOR_WRITEBACK_IO;
    }
    return 0;
}
int sector_writeback_flush(struct sector_writeback *c)
{
    unsigned i;
    if (c->failed) return SECTOR_WRITEBACK_IO;
    for (i = 0; i < c->capacity; ++i) if (c->slots[i].dirty) {
        if (!c->write || c->write(c->slots[i].lba, 1, c->slots[i].bytes) != 0) {
            c->failed = 1; return SECTOR_WRITEBACK_IO;
        }
        c->slots[i].dirty = 0;
    }
    return 0;
}
