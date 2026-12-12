#include "file_metadata.h"
void file_metadata_init(struct file_metadata *m)
{
    unsigned i;
    for (i = 0; i <= FILE_DESCRIPTOR_COUNT; ++i) m->dirty[i] = m->attributes[i] = m->unlinked[i] = 0;
}
void file_metadata_bind(struct file_metadata *m, struct file_handle *h,
    unsigned handle, unsigned attribute)
{
    struct file_handle *f = file_lookup(h, handle);
    if (f && f->used <= FILE_DESCRIPTOR_COUNT) {
        m->dirty[f->used] = m->unlinked[f->used] = 0;
        m->attributes[f->used] = (unsigned char)attribute;
    }
}
void file_metadata_mark(struct file_metadata *m, struct file_handle *h, unsigned handle)
{
    struct file_handle *f = file_lookup(h, handle);
    if (f && f->first != FILE_DEVICE && f->used <= FILE_DESCRIPTOR_COUNT)
        m->dirty[f->used] = 1;
}
void file_metadata_clear(struct file_metadata *m, struct file_handle *h, unsigned handle)
{
    struct file_handle *f = file_lookup(h, handle);
    if (f && f->used <= FILE_DESCRIPTOR_COUNT) m->dirty[f->used] = 0;
}
static int close_named(struct file_metadata *m, struct write_session *s,
    struct file_volume *v, struct file_handle *h, const unsigned char *access,
    const unsigned short *locations, unsigned handle, int (*now)(unsigned *), const unsigned char *name, int full)
{
    struct file_handle *f = file_lookup(h, handle);
    unsigned stamp, id;
    int status;
    if (!f || f->first == FILE_DEVICE) return 0;
    id = f->used;
    if (id > FILE_DESCRIPTOR_COUNT || !m->dirty[id]) return 0;
    /* No retries through a later close once the open state has been released. */
    m->dirty[id] = 0;
    if (!v->mounted || write_session_blocked(s)) return 0; /* cleanup after an earlier fault */
    status = now(&stamp);
    if (status || !stamp) return write_session_fail_io(s, v, -13), -13;
    if (full) return file_stamp_commit_full_named(s,v,h,access,locations,handle,stamp,m->attributes[id],name);
    return file_stamp_commit_named(s, v, h, access, locations, handle, stamp, m->attributes[id], name);
}

int file_metadata_close_named(struct file_metadata *m, struct write_session *s,
    struct file_volume *v, struct file_handle *h, const unsigned char *access,
    const unsigned short *locations, unsigned handle, int (*now)(unsigned *),
    const unsigned char name[11])
{
    return close_named(m,s,v,h,access,locations,handle,now,name,0);
}
int file_metadata_close_full_named(struct file_metadata *m, struct write_session *s,
    struct file_volume *v, struct file_handle *h, const unsigned char *access,
    const unsigned short *locations, unsigned handle, int (*now)(unsigned *),
    const unsigned char name[21])
{
    return close_named(m,s,v,h,access,locations,handle,now,name,1);
}

int file_metadata_close(struct file_metadata *m, struct write_session *s,
    struct file_volume *v, struct file_handle *h, const unsigned char *access,
    const unsigned short *locations, unsigned handle, int (*now)(unsigned *))
{
    return file_metadata_close_named(m, s, v, h, access, locations, handle, now, 0);
}
