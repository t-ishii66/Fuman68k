#include "file_attribute.h"
int file_attribute_query(const struct file_volume *v, const char *path)
{
    struct directory_slot slot;
    unsigned char old[32];
    int status = directory_edit_locate(v, path, &slot, old);
    if (status) return status == -23 ? -2 : status;
    return slot.exists ? old[11] : -2;
}
int file_attribute_set(struct write_session *s, struct file_volume *v,
    const char *path, unsigned attribute)
{
    struct directory_slot slot;
    unsigned char old[32], replacement[32];
    unsigned i;
    int status;
    if (attribute >= 65535) return -12; /* FFFF is the query convention. */
    attribute &= 255; /* Public ATR word stores its low byte. */
    if (!v->mounted || !s->writer.ready || s->error || s->writer.locked) return -13;
    status = directory_edit_locate(v, path, &slot, old);
    if (status == -13) return write_session_fail_io(s, v, status), -13;
    if (status) return status == -23 ? -2 : status;
    if (!slot.exists) return -2;
    for (i = 0; i < 32; ++i) replacement[i] = old[i];
    replacement[11] = (unsigned char)attribute;
    return directory_edit_commit(s, v, &slot, old, replacement);
}
