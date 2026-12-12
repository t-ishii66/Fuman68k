#include "write_session.h"
void write_session_init(struct write_session *s)
{
    fat_writer_init(&s->writer);
    s->attempted = s->error = 0;
}
int write_session_blocked(const struct write_session *s)
{
    return s->error != 0;
}
static int fail(struct write_session *s, struct file_volume *v, int error)
{
    s->error = error;
    s->writer.ready = 0;
    s->writer.locked = 1;
    v->mounted = 0;
    return error;
}
int write_session_fail_io(struct write_session *s, struct file_volume *v, int io_error)
{
    s->writer.last_io = io_error;
    return fail(s, v, FAT_CHANGE_IO);
}
int write_session_prepare(struct write_session *s, struct file_volume *v,
    const unsigned char *boot, unsigned char *mirror, unsigned char *work,
    int (*write)(unsigned long, unsigned long, const unsigned char *))
{
    int status;
    if (s->error) return FAT_CHANGE_LOCKED;
    if (s->attempted) return s->writer.ready ? 0 : FAT_CHANGE_LOCKED;
    if (!v->mounted) return FAT_CHANGE_LOCKED;
    s->attempted = 1;
    status = fat_writer_mount_cached(&s->writer, boot, (unsigned char *)v->fat,
                             mirror, work, v->read, write, v->root);
    return status ? fail(s, v, status) : 0;
}
static int complete(struct write_session *s, struct file_volume *v, int status)
{
    return s->writer.locked ? fail(s, v, status) : status;
}
int write_session_reserve(struct write_session *s, struct file_volume *v,
    unsigned long count, unsigned short tail, unsigned short *first)
{
    if (s->error || !v->mounted) return FAT_CHANGE_LOCKED;
    return complete(s, v, fat_writer_reserve(&s->writer, count, tail, first));
}
int write_session_release(struct write_session *s, struct file_volume *v,
    unsigned short first)
{
    if (s->error || !v->mounted) return FAT_CHANGE_LOCKED;
    return complete(s, v, fat_writer_release(&s->writer, first));
}

int write_session_shorten(struct write_session *s, struct file_volume *v,
    unsigned short first, unsigned long keep)
{
    if (s->error || !v->mounted) return FAT_CHANGE_LOCKED;
    return complete(s, v, fat_writer_shorten(&s->writer, first, keep));
}
