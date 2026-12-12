#include "file_inplace.h"
int file_inplace_check(struct file_volume *v, struct file_handle *handles,
    const unsigned char *access, unsigned handle, unsigned count)
{
    struct file_handle *f;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    if (f->first == FILE_DEVICE || f->used > FILE_DESCRIPTOR_COUNT ||
        (access[f->used] != 1 && access[f->used] != 2)) return -12;
    if (!v->mounted || !file_chain_valid(v, f)) return -13;
    /* Reject unsupported growth/truncation BEFORE changing any byte. */
    if (f->position > f->size || count > f->size - f->position ||
        (!count && f->position != f->size)) return -12;
    return 0;
}
int file_inplace_write(struct write_session *session, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access, unsigned handle,
    const unsigned char *source, unsigned count)
{
    struct file_handle *f;
    unsigned done = 0, skip, offset;
    unsigned short cluster;
    int result = file_inplace_check(v, handles, access, handle, count);
    if (result || !count) return result;
    if (!session->writer.ready || session->error) return -13;
    f = file_lookup(handles, handle);
    skip = f->position >> 10; offset = f->position & 1023; cluster = f->first;
    while (skip--) cluster = fat12_next(v->fat, cluster);
    while (done < count) {
        unsigned i, n = 1024 - offset;
        unsigned long lba = v->layout.data_lba + cluster - 2;
        if (n > count - done) n = count - done;
        result = v->read(lba, 1, v->scratch);
        if (result < 0) {
            write_session_fail_io(session, v, result);
            return -13;
        }
        for (i = 0; i < n; ++i) v->scratch[offset + i] = source[done + i];
        result = session->writer.write(lba, 1, v->scratch);
        if (result) {
            write_session_fail_io(session, v, result);
            return -13;
        }
        done += n; f->position += n; offset = 0;
        if (done < count) cluster = fat12_next(v->fat, cluster);
    }
    return (int)done;
}
