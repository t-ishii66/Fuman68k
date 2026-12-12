#include "file_delete.h"
static int remove_entry(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned char *unlinked,
    const unsigned char *dirty, const char *path)
{
    struct directory_slot slot;
    struct file_handle previous;
    unsigned char old[32], replacement[32];
    unsigned i, location;
    int status;
    if (!v->mounted || !s->writer.ready || s->error || s->writer.locked) return -13;
    status = directory_edit_locate(v, path, &slot, old);
    if (status == -13) return write_session_fail_io(s, v, status), -13;
    if (status) return status == -23 ? -2 : status;
    if (!slot.exists) return -2;
    if (old[11] & 0x19) return -19;
    location = slot.lba * 32 + slot.offset / 32 + 1;
    /* Preflight every open identity before mutation, resolving DUP owners. */
    for (i = 0; i < FILE_DESCRIPTOR_COUNT; ++i) {
        const struct file_handle *f;
        unsigned id = handles[i].used, owner = handles[i].owner;
        if (!id || locations[id] != location || (unlinked && unlinked[id])) continue;
        if (!unlinked || (access[id] != 0 && !dirty)) return -12;
        if (owner >= FILE_DESCRIPTOR_COUNT || !handles[owner].used ||
            handles[owner].owner != owner) return -12;
        f = handles + owner;
        if (f->size > 1024) {
            /* Public clean and dirty mode1/2 streams allow DELETE.
             * Old-handle I/O remains a separate contract. */
            if (!dirty || !file_chain_exact_valid(v, f)) return -12;
            if (access[id] > 2) return -12;
        } else if (f->first && (f->first < 2 || f->first > v->layout.cluster_limit ||
                   fat12_next(v->fat, f->first) < 0xff8)) return -12;
    }
    previous.first = fat_le16(old + 26);
    previous.size = (file_u32)old[28] | ((file_u32)old[29] << 8) |
        ((file_u32)old[30] << 16) | ((file_u32)old[31] << 24);
    if (!file_chain_exact_valid(v, &previous)) return -13;
    for (i = 0; i < 32; ++i) replacement[i] = old[i];
    replacement[0] = 0xe5;
    status = directory_edit_commit(s, v, &slot, old, replacement);
    if (status) return status;
    if (previous.first && write_session_release(s, v, previous.first)) return -13;
    if (unlinked)
        for (i = 0; i < FILE_DESCRIPTOR_COUNT; ++i)
            if (handles[i].used && locations[handles[i].used] == location)
                unlinked[handles[i].used] = 1;
    return 0;
}

int file_delete_closed(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned short *locations, const char *path)
{
    return remove_entry(s, v, handles, 0, locations, 0, 0, path);
}
int file_delete_readers(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned char *unlinked, const char *path)
{
    return remove_entry(s, v, handles, access, locations, unlinked, 0, path);
}
int file_delete_live(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned char *unlinked,
    const unsigned char *dirty, const char *path)
{
    return remove_entry(s, v, handles, access, locations, unlinked, dirty, path);
}
int file_unlinked_read(struct file_volume *v, struct file_handle *f,
    unsigned char *destination, unsigned count)
{
    unsigned i;
    if (!v->mounted) return -13;
    if (!count || f->position >= f->size) return 0;
    if (f->first < 2 || f->first > v->layout.cluster_limit) return -13;
    if (count > f->size - f->position) count = f->size - f->position;
    /* Native multi-cluster reads at the first boundary enter the management
     * error dialogue. Refuse that unsupported branch without I/O or movement. */
    if (f->size > 1024 && (f->position >= 1024 || count >= 1024 - f->position)) return -13;
    if (v->read(v->layout.data_lba + f->first - 2, 1, v->scratch) < 0) return -13;
    for (i = 0; i < count; ++i) destination[i] = v->scratch[f->position + i];
    f->position += count;
    return count;
}

int file_unlinked_boundary_prepare(struct file_volume *v, struct file_handle *f,
    unsigned char *destination, unsigned count)
{
    unsigned i, length;
    if (!v->mounted) return -13;
    if (!destination || f->size <= 1024 || f->position >= 1024 ||
        count < 1024 - f->position || f->first < 2 ||
        f->first > v->layout.cluster_limit || fat12_next(v->fat, f->first) != 0) return -12;
    /* The public aligned READ0+1024 enters the error before transfer, unlike
     * the partial-sector READ1023+1/+2 paths. */
    if (!f->position && count >= 1024) return 0;
    if (v->read(v->layout.data_lba + f->first - 2, 1, v->scratch) < 0) return -13;
    length = 1024 - f->position;
    for (i = 0; i < length; ++i) destination[i] = v->scratch[f->position + i];
    return 0;
}

/* Reallocation can make the old slot and cached first cluster writable again.
 * Refuse absent/reused-other-cluster/management entries before touching data. */
int file_unlinked_rebound(struct write_session *s, struct file_volume *v,
    const struct file_handle *f, unsigned short location)
{
    unsigned long lba;
    unsigned offset;
    const unsigned char *entry;
    int status;
    if (!v->mounted || !s->writer.ready || write_session_blocked(s)) return -13;
    if (!location || f->size > 1024 || f->first < 2 ||
        f->first > v->layout.cluster_limit || !file_chain_exact_valid(v, f)) return -12;
    lba = (location - 1) / 32; offset = ((location - 1) % 32) * 32;
    if (lba < v->layout.root_lba || lba >= v->layout.data_lba + v->layout.cluster_limit - 1) return -12;
    status = v->read(lba, 1, v->scratch);
    if (status < 0) return write_session_fail_io(s, v, status), -13;
    entry = v->scratch + offset;
    if ((entry[11] & 0x18) || !file_entry_current_valid(v, f->first, entry)) return -12;
    return 0;
}

int file_unlinked_free_check(struct write_session *s, struct file_volume *v,
    const struct file_handle *f, unsigned short location, const unsigned char name[11])
{
    unsigned long lba;
    unsigned offset, i;
    file_u32 size;
    const unsigned char *entry;
    int status;
    if (!v->mounted || !s->writer.ready || write_session_blocked(s)) return -13;
    if (!name || !location || !f->size || f->size > 1024 || f->first < 2 ||
        f->first > v->layout.cluster_limit || fat12_next(v->fat, f->first) != 0) return -12;
    lba = (location - 1) / 32; offset = ((location - 1) % 32) * 32;
    if (lba < v->layout.root_lba || lba >= v->layout.data_lba + v->layout.cluster_limit - 1) return -12;
    status = v->read(lba, 1, v->scratch);
    if (status < 0) return write_session_fail_io(s, v, status), -13;
    entry = v->scratch + offset;
    if (entry[0] != 0xe5 || (entry[11] & 0x18) || fat_le16(entry + 26) != f->first) return -12;
    for (i = 1; i < 11; ++i) if (entry[i] != name[i]) return -12;
    size = (file_u32)entry[28] | ((file_u32)entry[29] << 8) |
        ((file_u32)entry[30] << 16) | ((file_u32)entry[31] << 24);
    return size == f->size ? 0 : -12;
}
