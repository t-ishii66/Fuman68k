#include "file_truncate.h"
int file_truncate(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle)
{
    struct file_handle *f;
    struct directory_slot slot;
    unsigned char old[32], replacement[32];
    unsigned total, keep, i;
    unsigned short location, first;
    int status;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    if (f->first == FILE_DEVICE || f->used > FILE_DESCRIPTOR_COUNT ||
        (access[f->used] != 1 && access[f->used] != 2)) return -12;
    if (!v->mounted || !file_chain_valid(v, f)) return -13;
    if (f->position > f->size) return -12;
    if (f->position == f->size) return 0;
    if (!s->writer.ready || s->error || s->writer.locked) return -13;
    location = locations[f->used];
    if (!location) return -13;
    slot.lba = (location - 1) / 32; slot.offset = ((location - 1) % 32) * 32;
    slot.exists = 1; slot.successor = 0;
    if (slot.lba < v->layout.root_lba ||
        slot.lba >= v->layout.data_lba + v->layout.cluster_limit - 1)
        return write_session_fail_io(s, v, -13), -13;
    status = v->read(slot.lba, 1, v->scratch);
    if (status < 0) return write_session_fail_io(s, v, status), -13;
    for (i = 0; i < 32; ++i) old[i] = replacement[i] = v->scratch[slot.offset + i];
    if (!file_entry_current_valid(v, f->first, old))
        return write_session_fail_io(s, v, -13), -13;
    total = f->position;
    keep = (total >> 10) + 1; /* Human keeps the cluster containing the cursor. */
    first = keep ? f->first : 0;
    replacement[26] = (unsigned char)first; replacement[27] = (unsigned char)(first >> 8);
    for (i = 0; i < 4; ++i) replacement[28 + i] = (unsigned char)(total >> (i * 8));
    /* Publish the shorter size before freeing clusters. A failure may leave
     * an overlong chain, but never a live entry referencing reusable clusters. */
    status = directory_edit_commit(s, v, &slot, old, replacement);
    if (status) return status;
    status = write_session_shorten(s, v, f->first, keep);
    if (status) {
        if (v->mounted) write_session_fail_io(s, v, status);
        return -13;
    }
    /* Only this open owner changes; DUP aliases resolve to the same state. */
    f->size = total; f->first = first;
    return 0;
}
