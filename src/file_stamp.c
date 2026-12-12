#include "file_stamp.h"
static int commit_named(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations,
    unsigned handle, file_u32 stamp, int attribute, const unsigned char *name, int full)
{
    struct file_handle *f;
    struct directory_slot slot;
    unsigned char old[32], replacement[32];
    unsigned i, location;
    int status;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    if (f->first == FILE_DEVICE) return stamp ? 0 : -1;
    if (f->used > FILE_DESCRIPTOR_COUNT ||
        (access[f->used] != 1 && access[f->used] != 2)) return -12;
    if (!v->mounted || !file_chain_valid(v, f) || !s->writer.ready ||
        s->error || s->writer.locked) return -13;
    location = locations[f->used];
    if (!location) return -13;
    slot.lba = (location - 1) / 32;
    slot.offset = ((location - 1) % 32) * 32;
    slot.exists = 1; slot.successor = 0;
    if (slot.lba < v->layout.root_lba ||
        slot.lba >= v->layout.data_lba + v->layout.cluster_limit - 1)
        return write_session_fail_io(s, v, -13), -13;
    status = v->read(slot.lba, 1, v->scratch);
    if (status < 0) return write_session_fail_io(s, v, status), -13;
    for (i = 0; i < 32; ++i) old[i] = replacement[i] = v->scratch[slot.offset + i];
    if (!file_entry_current_valid(v, f->first, old))
        return write_session_fail_io(s, v, -13), -13;
    if (attribute >= 0) replacement[11] = (unsigned char)attribute;
    if (name) {
        for (i = 0; i < 11; ++i) replacement[i] = name[i];
        if (full) for (i = 0; i < 10; ++i) replacement[12+i] = name[11+i];
    }
    /* FILEDATE/dirty CLOSE republishes this owner's cached logical size. */
    for (i = 0; i < 4; ++i) replacement[28 + i] = (unsigned char)(f->size >> (i * 8));
    replacement[22] = (unsigned char)stamp;
    replacement[23] = (unsigned char)(stamp >> 8);
    replacement[24] = (unsigned char)(stamp >> 16);
    replacement[25] = (unsigned char)(stamp >> 24);
    status = directory_edit_commit(s, v, &slot, old, replacement);
    if (status) return status;
    /* DUP resolves to this owner; independent OPEN keeps its own snapshot. */
    f->stamp = stamp;
    return 0;
}

int file_stamp_commit_named(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle, file_u32 stamp, int attribute,
    const unsigned char name[11])
{
    return commit_named(s,v,handles,access,locations,handle,stamp,attribute,name,0);
}
int file_stamp_commit_full_named(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle, file_u32 stamp, int attribute,
    const unsigned char name[21])
{
    return commit_named(s,v,handles,access,locations,handle,stamp,attribute,name,1);
}

int file_stamp_commit(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle, file_u32 stamp, int attribute)
{
    return file_stamp_commit_named(s, v, handles, access, locations, handle, stamp, attribute, 0);
}

int file_stamp_set(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle, file_u32 stamp)
{
    struct file_handle *f;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    if (f->first == FILE_DEVICE) return stamp ? 0 : -1;
    if (!stamp) return (file_s32)f->stamp;
    return file_stamp_commit(s, v, handles, access, locations, handle, stamp, -1);
}
