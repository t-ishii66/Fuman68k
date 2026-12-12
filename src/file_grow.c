#include "file_grow.h"
/* A positive write ending at an aligned EOF keeps the next cursor cluster
 * when space permits. It is optional: lack of room must not lose data bytes.
 * The opt-in compatibility policy leaves unwritten sector bytes intact. */
static int reserve_eof_spare(struct write_session *s, struct file_volume *v,
    const struct file_handle *f)
{
    unsigned short tail = f->first, allocated, candidate;
    unsigned count = 1, i;
    int status;
    while (fat12_next(v->fat, tail) < 0xff8) {
        tail = fat12_next(v->fat, tail); ++count;
    }
    if (count > (f->size >> 10)) return 0;
    for (candidate = 2; candidate <= v->layout.cluster_limit; ++candidate)
        if (!fat12_next(v->fat, candidate)) break;
    if (candidate > v->layout.cluster_limit) return 0;
    if (!s->writer.ready || s->error || s->writer.locked) return -13;
    status = write_session_reserve(s, v, 1, tail, &allocated);
    if (status == FAT_CHANGE_FULL) return 0;
    if (status) return -13;
    if (fat_writer_growth_residue_enabled(&s->writer)) return 0;
    for (i = 0; i < 1024; ++i) v->scratch[i] = 0;
    status = s->writer.write(v->layout.data_lba + allocated - 2, 1, v->scratch);
    return status ? (write_session_fail_io(s, v, status), -13) : 0;
}
int file_grow_write(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle,
    const unsigned char *source, unsigned count)
{
    struct file_handle *f;
    struct directory_slot slot;
    unsigned char old[32], replacement[32];
    unsigned total, old_clusters, needed, capacity, free_clusters = 0, i;
    int free_known = 0;
    unsigned short tail, allocated, location;
    int status;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    if (f->first == FILE_DEVICE || f->used > FILE_DESCRIPTOR_COUNT ||
        (access[f->used] != 1 && access[f->used] != 2)) return -12;
    if (!v->mounted || !file_chain_valid(v, f)) return -13;
    if (f->position > f->size || count > 0x7fffffffU) return -12;
    if (count <= f->size - f->position) {
        if (count && f->position + count == f->size && !(f->size & 1023)) {
            status = reserve_eof_spare(s, v, f);
            if (status) return status;
        }
        return file_inplace_write(s, v, handles, access, handle, source, count);
    }
    if (!s->writer.ready || s->error || s->writer.locked) return -13;
    old_clusters = f->first != 0;
    tail = f->first;
    while (tail && fat12_next(v->fat, tail) < 0xff8) {
        tail = fat12_next(v->fat, tail); ++old_clusters;
    }
    capacity = old_clusters * 1024 - f->position;
    if (count > capacity) {
        free_known = 1;
        for (i = 2; i <= v->layout.cluster_limit; ++i)
            if (!fat12_next(v->fat, (unsigned short)i)) {
                capacity += 1024; ++free_clusters;
            }
        if (count > capacity) count = capacity;
    }
    /* Capacity exhaustion is a short successful write, not an I/O failure.
     * No bytes means no cursor, size, directory or dirty-date change. */
    if (!count) return 0;
    if (count <= f->size - f->position)
        return file_inplace_write(s, v, handles, access, handle, source, count);
    location = locations[f->used];
    if (!location) return -13;
    slot.lba = (location - 1) / 32; slot.offset = ((location - 1) % 32) * 32;
    slot.exists = 1; slot.successor = 0;
    if (v->read(slot.lba, 1, v->scratch) < 0)
        return write_session_fail_io(s, v, -13), -13;
    for (i = 0; i < 32; ++i) old[i] = replacement[i] = v->scratch[slot.offset + i];
    if (!file_entry_current_valid(v, f->first, old))
        return write_session_fail_io(s, v, -13), -13;
    total = f->position + count;
    needed = (total + 1023) >> 10;
    if (!(total & 1023) && needed >= old_clusters) {
        if (!free_known)
            for (i = 2; i <= v->layout.cluster_limit; ++i)
                if (!fat12_next(v->fat, (unsigned short)i)) ++free_clusters;
        if (free_clusters > needed - old_clusters) ++needed;
    }
    if (needed > old_clusters) {
        status = write_session_reserve(s, v, needed - old_clusters, tail, &allocated);
        if (status) return status == FAT_CHANGE_FULL ? -23 : -13;
        if (!old_clusters) f->first = allocated;
        /* Standalone callers retain zero initialization. Mounted compatibility
         * writes preserve unwritten tails and spare bytes in the existing media. */
        tail = allocated;
        for (i = old_clusters; !fat_writer_growth_residue_enabled(&s->writer) && i < needed; ++i) {
            unsigned j;
            for (j = 0; j < 1024; ++j) v->scratch[j] = 0;
            status = s->writer.write(v->layout.data_lba + tail - 2, 1, v->scratch);
            if (status) return write_session_fail_io(s, v, status), -13;
            tail = fat12_next(v->fat, tail);
        }
    }
    /* The volume is single-threaded. A provisional size makes the validated
     * expanded chain usable by the shared sector writer. Failure locks all
     * normal-file operations; never return success with an unpublished size. */
    f->size = total;
    status = file_inplace_write(s, v, handles, access, handle, source, count);
    if (status < 0) return status;
    replacement[26] = (unsigned char)f->first; replacement[27] = (unsigned char)(f->first >> 8);
    for (i = 0; i < 4; ++i) replacement[28 + i] = (unsigned char)(total >> (i * 8));
    status = directory_edit_commit(s, v, &slot, old, replacement);
    if (status) {
        if (v->mounted) write_session_fail_io(s, v, status);
        return -13;
    }
    /* DUP resolves to f. Independent OPEN retains its size/first snapshot. */
    return (int)count;
}
