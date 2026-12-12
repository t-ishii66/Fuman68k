#include "file_deferred.h"
static int room(struct sector_writeback *data, unsigned long first, unsigned long second,
    int spare)
{
    unsigned i, free = 0;
    if (data->lru) return data->capacity >= (unsigned)(1 + spare);
    int need_first = 1, need_second = spare;
    for (i = 0; i < data->capacity; ++i) {
        if (!data->slots[i].dirty) ++free;
        else {
            if (data->slots[i].lba == first) need_first = 0;
            if (data->slots[i].lba == second) need_second = 0;
        }
    }
    return free >= (unsigned)(need_first + need_second);
}
static int room_request(struct sector_writeback *data, const unsigned long *lbas,
    unsigned count)
{
    unsigned i, j, free = 0, needed = count;
    if (data->lru) return data->capacity >= count;
    for (i = 0; i < data->capacity; ++i) {
        if (!data->slots[i].dirty) ++free;
        else for (j = 0; j < count; ++j)
            if (data->slots[i].lba == lbas[j]) { --needed; break; }
    }
    return free >= needed;
}
static int fail(struct write_session *s, struct file_volume *v)
{
    write_session_fail_io(s, v, -13); return -13;
}
int file_deferred_unlinked_write(struct write_session *s, struct file_volume *v,
    struct sector_writeback *data, struct pending_fat *pending,
    struct file_handle *f, unsigned short location, const unsigned char name[11],
    const unsigned char *source, unsigned count)
{
    unsigned i, end;
    unsigned short spare = 0, allocated = 0;
    unsigned long lba, spare_lba = 0;
    int status, freed;
    if (!v->mounted || write_session_blocked(s) || !s->writer.ready || s->writer.locked)
        return -13;
    if (data->failed) return fail(s, v);
    if (!f || !source || !count || f->size > 1024 || f->position > f->size ||
        f->position >= 1024 || count > 1024 - f->position ||
        f->first < 2 || f->first > v->layout.cluster_limit) return -12;
    end = f->position + count;
    freed = fat12_next(v->fat, f->first) == 0;
    if (freed) {
        /* Only the independently measured WRITE1@0 of a nonempty free stream. */
        if (!f->size || f->position || count != 1) return -12;
        status = file_unlinked_free_check(s, v, f, location, name);
    } else status = file_unlinked_rebound(s, v, f, location);
    if (status) return status;
    if (!freed && end == 1024 && fat12_next(v->fat, f->first) >= 0xff8) {
        spare = fat_writer_next_free(&s->writer);
        if (spare && pending->count >= pending->capacity) return FILE_DEFERRED_FULL;
    }
    lba = v->layout.data_lba + f->first - 2;
    if (spare) spare_lba = v->layout.data_lba + spare - 2;
    if (!room(data, lba, spare_lba, spare != 0)) return FILE_DEFERRED_FULL;
    if (sector_writeback_read(data, lba, v->scratch)) return fail(s, v);
    for (i = 0; i < count; ++i) v->scratch[f->position + i] = source[i];
    if (spare) {
        status = pending_fat_reserve(pending, s, v, f->first, &allocated);
        if (status || allocated != spare) return fail(s, v);
    }
    /* Capacity and all fallible reads were checked before reserving or moving.
     * An unexpected staging failure invalidates the volume rather than claiming
     * successful publication of only part of the request.
     */
    if (sector_writeback_stage(data, lba, v->scratch)) return fail(s, v);
    if (spare) {
        for (i = 0; i < 1024; ++i) v->scratch[i] = 0;
        if (sector_writeback_stage(data, spare_lba, v->scratch)) return fail(s, v);
    }
    f->position = end;
    if (f->size < end) f->size = end;
    return (int)count;
}

static int regular_write(struct write_session *s, struct file_volume *v,
    struct sector_writeback *data, struct file_handle *f, unsigned short location,
    const unsigned char name[11], const unsigned char *source, unsigned count, int renamed)
{
    unsigned i, j, offset, skip, split, sectors, copied, bulk_start, bulk_count, remaining;
    unsigned short cluster;
    unsigned long lba, lbas[3];
    unsigned char *entry, *buffers[3];
    file_u32 size;
    if (!v->mounted || write_session_blocked(s) || !s->writer.ready || s->writer.locked)
        return -13;
    if (data->failed) return fail(s, v);
    if (!f || !source || !name || !count || !f->size || f->position >= f->size ||
        f->first < 2 || f->first > v->layout.cluster_limit || !location)
        return FILE_DEFERRED_SKIP;
    /* Keep allocation out of this data-only path; at most three sectors.
     * Aligned EOF may reserve a spare cluster, unlike an interior boundary. */
    if (f->size > 77UL * 2 * 8 * 1024 || count > f->size - f->position ||
        count > 3072 - (f->position & 1023) ||
        (!(f->size & 1023) && count == f->size - f->position) ||
        fat12_chain_check(v->fat, v->layout.cluster_limit, f->first,
            (f->size + 1023) >> 10) != FAT12_CHAIN_OK)
        return FILE_DEFERRED_SKIP;
    cluster = f->first; skip = f->position >> 10;
    for (i = 0; i < skip; ++i) cluster = fat12_next(v->fat, cluster);
    lba = (location - 1) / 32; offset = ((location - 1) % 32) * 32;
    if (lba < v->layout.root_lba || lba >= v->layout.data_lba + v->layout.cluster_limit - 1)
        return fail(s, v);
    if (v->read(lba, 1, v->scratch) < 0) return fail(s, v);
    entry = v->scratch + offset;
    if (!entry[0] || entry[0] == 0xe5 || (entry[11] & 0x18) || fat_le16(entry+26) != f->first)
        return FILE_DEFERRED_SKIP;
    size = (file_u32)entry[28] | ((file_u32)entry[29]<<8) | ((file_u32)entry[30]<<16) | ((file_u32)entry[31]<<24);
    if (size != f->size) return FILE_DEFERRED_SKIP;
    if (!renamed || f->position || count != 1 || f->size > 1024)
        for (i = 0; i < 11; ++i) if (entry[i] != name[i]) return FILE_DEFERRED_SKIP;
    offset = f->position & 1023;
    sectors = (offset + count + 1023) >> 10;
    if (sectors > 1 && !s->writer.work) return FILE_DEFERRED_SKIP;
    for (i = 0; i < sectors; ++i) {
        lbas[i] = v->layout.data_lba + cluster - 2;
        buffers[i] = i + 1 == sectors ? v->scratch : s->writer.work + i * 1024;
        if (i + 1 < sectors) cluster = fat12_next(v->fat, cluster);
    }
    if (!room_request(data, lbas, sectors)) return FILE_DEFERRED_FULL;
    /* The temporary FAT work area is rebuilt before FAT mutation. Borrow its
     * two pages plus scratch, completing all reads before overlay or writes. */
    for (i = 0; i < sectors; ++i)
        if (sector_writeback_read(data, lbas[i], buffers[i])) return fail(s, v);
    copied = 0;
    for (i = 0; i < sectors; ++i) {
        unsigned begin = i ? 0 : offset;
        split = 1024 - begin;
        if (split > count - copied) split = count - copied;
        for (j = 0; j < split; ++j) buffers[i][begin + j] = source[copied + j];
        copied += split;
    }
    /* After a leading partial page, only a remainder larger than one page
     * enters the direct full-page path. An exactly one-page tail stays cached. */
    bulk_start = offset != 0;
    remaining = count;
    if (offset) remaining -= count < 1024 - offset ? count : 1024 - offset;
    bulk_count = remaining > 1024 ? remaining >> 10 : 0;
    for (i = bulk_start; i < bulk_start + bulk_count; ++i) {
        int status = s->writer.write(lbas[i], 1, buffers[i]);
        if (status) { write_session_fail_io(s, v, status); return -13; }
        sector_writeback_cohere(data, lbas[i], 1, buffers[i]);
    }
    for (i = 0; i < sectors; ++i)
        if ((i < bulk_start || i >= bulk_start + bulk_count) &&
            sector_writeback_stage(data, lbas[i], buffers[i])) return fail(s, v);
    f->position += count;
    return (int)count;
}

int file_deferred_regular_write(struct write_session *s, struct file_volume *v,
    struct sector_writeback *data, struct file_handle *f, unsigned short location,
    const unsigned char name[11], const unsigned char *source, unsigned count)
{
    return regular_write(s, v, data, f, location, name, source, count, 0);
}
int file_deferred_renamed_write(struct write_session *s, struct file_volume *v,
    struct sector_writeback *data, struct file_handle *f, unsigned short location,
    const unsigned char name[11], const unsigned char *source, unsigned count)
{
    /* A name-only rename keeps the saved location/first/size coherent. Old
     * CLOSE republishes the owner's cached name through existing metadata. */
    return regular_write(s, v, data, f, location, name, source, count, 1);
}

int file_deferred_moved_write(struct write_session *s, struct file_volume *v,
    struct sector_writeback *data, struct file_handle *f, unsigned short location,
    const unsigned char name[11], const unsigned char *source, unsigned count)
{
    /* RENAME rebinds saved location to the target while retaining cached name.
     * Keep data deferred; CLOSE still performs sharing Ignore separately. */
    return regular_write(s, v, data, f, location, name, source, count, 1);
}
