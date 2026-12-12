#include "file_create.h"
#include "file_recreate_readers_v1.h"
static int create_empty(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, struct file_ownership *ownership,
    unsigned char *access, unsigned short *locations,
    const unsigned char *unlinked, const char *path, unsigned attribute, file_u32 stamp, unsigned exclusive)
{
    struct directory_slot slot;
    struct file_handle previous;
    unsigned char old[32], replacement[32];
    unsigned i, descriptor, identity;
    unsigned short first = 0, allocated;
    const char *leaf = path;
    int status, full, fresh, reuse = 0, retain = 0;
    /* Public ATR word: only literal zero defaults to archive.
     * Volume entries grant a handle but have no data chain. */
    if (attribute > 65535) return -12;
    fresh = !exclusive && (attribute & 0x8000) != 0;
    attribute = attribute ? attribute & 255 : 0x20;
    if (!v->mounted || !s->writer.ready || s->error || s->writer.locked) return -13;
    status = fresh ? directory_edit_locate_new(v, path, &slot, old) :
                     directory_edit_locate(v, path, &slot, old);
    full = status == -23;
    if (status && !full) return status;
    if (!full && slot.exists && exclusive) return -80;
    if (!full && slot.exists) {
        if (old[11] & 8) return -19; /* Existing volume entries cannot be recreated. */
        if (old[11] & 0x10) return -5;
        if (old[11] & 1) return -19;
        previous.first = fat_le16(old + 26);
        previous.size = (file_u32)old[28] | ((file_u32)old[29] << 8) |
            ((file_u32)old[30] << 16) | ((file_u32)old[31] << 24);
        if (!file_chain_valid(v, &previous)) return -13;
        first = previous.first;
        status = file_recreate_readers_policy(v, handles, access, locations,
            unlinked, (unsigned short)(slot.lba * 32 + slot.offset / 32 + 1),
            &previous, attribute);
        if (status < 0) return status;
        if (status == 1) {
            reuse = first != 0;
            if (previous.size) retain = 1;
        }
    }
    for (descriptor = 0; descriptor < FILE_DESCRIPTOR_COUNT; ++descriptor)
        if (!handles[descriptor].used) break;
    if (descriptor == FILE_DESCRIPTOR_COUNT) return -4;
    for (identity = FILE_FIRST_HANDLE + 1; identity <= FILE_DESCRIPTOR_COUNT; ++identity) {
        if(file_ctty_identity_available(handles,identity)) break;
    }
    if (identity > FILE_DESCRIPTOR_COUNT) return -4;
    leaf = human_path_leaf(path);
    for (i = 0; i < 32; ++i) replacement[i] = 0;
    if (!human_name_parse_entry(leaf, replacement)) return -2;
    replacement[11] = (unsigned char)attribute;
    for (i = 0; i < 4; ++i) replacement[22 + i] = (unsigned char)(stamp >> (i * 8));
    /* Allocate before publishing. The mounted compatibility policy preserves
     * a newly reserved regular-file sector; standalone callers default to zero. */
    if (full) {
        if (fresh && leaf == path) return -24; /* Public fixed-root directory full. */
        status = fresh ? directory_edit_extend_new(s, v, path, &slot, old) :
                         directory_edit_extend(s, v, path, &slot, old);
        if (status) return status;
    }
    if (first && !reuse && !(attribute & 0x18) &&
        fat_writer_recreate_release_enabled(&s->writer)) {
        unsigned char unpublished[32];
        /* Closed regular file: detach storage before releasing it. An I/O
         * failure must not leave a directory referring to freed clusters. */
        for (i = 0; i < 32; ++i) unpublished[i] = old[i];
        for (i = 26; i < 32; ++i) unpublished[i] = 0;
        status = directory_edit_commit(s, v, &slot, old, unpublished);
        if (status) return status;
        for (i = 0; i < 32; ++i) old[i] = unpublished[i];
        status = write_session_release(s, v, first);
        if (status) return -13;
        first = 0;
    }
    if (attribute & 8) {
        /* Public volume CREATE publishes cluster0/size0, even on a full disk.
         * Never allocate or zero file data for this distinct stream type. */
        allocated = 0;
        status = directory_edit_commit(s, v, &slot, old, replacement);
        if (status) return status;
    } else {
        if (reuse) { allocated = first; status = 0; }
        else status = write_session_reserve(s, v, 1, 0, &allocated);
        if (status) {
            if (status == FAT_CHANGE_FULL && first) {
                /* A full volume can recreate a closed allocated file in place.
                 * Publish size0 before reusing its data or releasing its tail. */
                allocated = first; reuse = 1;
            } else if (status == FAT_CHANGE_FULL) {
                /* Public full-media recreation of a compact empty entry leaves
                 * a tombstone despite returning the capacity error. */
                if (slot.exists) {
                    for (i = 0; i < 32; ++i) replacement[i] = old[i];
                    replacement[0] = 0xe5;
                    status = directory_edit_commit(s, v, &slot, old, replacement);
                    if (status) return status;
                }
                return -23;
            } else return -13;
        }
        replacement[26] = (unsigned char)allocated;
        replacement[27] = (unsigned char)(allocated >> 8);
        if (reuse) {
            status = directory_edit_commit(s, v, &slot, old, replacement);
            if (status) return status;
        }
        /* An unlinked stream still reads this physical first cluster. Keep
         * its bytes when allocation reuses it; otherwise preserve zero-init. */
        if (unlinked && !reuse)
            for (i = 0; i < FILE_DESCRIPTOR_COUNT; ++i)
                if (handles[i].used && unlinked[handles[i].used]) {
                    struct file_handle *f = file_lookup(handles, i);
                    if (f && f->first == allocated) { retain = 1; break; }
                }
        if (!reuse && !(attribute & 0x18) &&
            fat_writer_create_residue_enabled(&s->writer)) retain = 1;
        if (!retain) {
            for (i = 0; i < 1024; ++i) v->scratch[i] = 0;
            status = s->writer.write(v->layout.data_lba + allocated - 2, 1, v->scratch);
            if (status) return write_session_fail_io(s, v, status), -13;
        }
        if (!reuse) {
            status = directory_edit_commit(s, v, &slot, old, replacement);
            if (status) return status;
        }
    }
    if (first && (reuse ? write_session_shorten(s, v, first, 1) :
                         write_session_release(s, v, first))) return -13;
    handles[descriptor].size = handles[descriptor].position = 0;
    handles[descriptor].first = allocated; handles[descriptor].stamp = stamp;
    handles[descriptor].used = identity; handles[descriptor].owner = descriptor;
    file_ctty_identity_opened(handles,identity);
    ownership->descriptor[descriptor] = ownership->current;
    access[identity] = 2;
    locations[identity] = (unsigned short)(slot.lba * 32 + slot.offset / 32 + 1);
    return descriptor;
}

int file_create_empty(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, struct file_ownership *ownership,
    unsigned char *access, unsigned short *locations,
    const char *path, unsigned attribute, file_u32 stamp)
{
    return create_empty(s, v, handles, ownership, access, locations, 0, path, attribute, stamp, 0);
}
int file_create_live(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, struct file_ownership *ownership,
    unsigned char *access, unsigned short *locations, const unsigned char *unlinked,
    const char *path, unsigned attribute, file_u32 stamp)
{
    return create_empty(s, v, handles, ownership, access, locations, unlinked, path, attribute, stamp, 0);
}

int file_create_exclusive(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, struct file_ownership *ownership,
    unsigned char *access, unsigned short *locations, const unsigned char *unlinked,
    const char *path, unsigned attribute, file_u32 stamp)
{
    return create_empty(s, v, handles, ownership, access, locations, unlinked, path, attribute, stamp, 1);
}
