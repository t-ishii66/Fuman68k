/* Independent released readonly CREATE head snapshot, not generic FAT recovery. */
#ifndef FUMAN_FILE_RECREATE_READ_V2_H
#define FUMAN_FILE_RECREATE_READ_V2_H
#include "file_core.h"
#define FILE_RECREATE_READ_OTHER (-65538)
#define FILE_RECREATE_READ_MANAGEMENT (-65537)
static inline file_s32 file_recreate_read_v2(struct file_volume *v,
    struct file_handle *handles, unsigned handle, unsigned char *destination,
    file_u32 count, unsigned moved, unsigned access, unsigned unlinked)
{
    struct file_handle *f = file_lookup(handles, handle);
    file_u32 i;
    if (!f || !moved || access || unlinked || f->size <= 1024 ||
        f->first < 2 || f->first > v->layout.cluster_limit ||
        fat12_next(v->fat, f->first) != 0) return FILE_RECREATE_READ_OTHER;
    if (!v->mounted || f->size > 77U * 2 * 8 * 1024) return -13;
    if (!count || f->position >= f->size) return 0;
    if (count > f->size - f->position) count = f->size - f->position;
    /* Public boundary3: transfer the remaining released-head prefix before
     * management action, retaining cursor/date/EOF. pos0 crossing is unmeasured. */
    if (f->position >= 1024) return FILE_RECREATE_READ_MANAGEMENT;
    if (count >= 1024 - f->position) {
        if (!f->position) return FILE_RECREATE_READ_MANAGEMENT;
        if (v->read(v->layout.data_lba + f->first - 2, 1, v->scratch) < 0) return -13;
        for (i = 0; i < 1024 - f->position; ++i)
            destination[i] = v->scratch[f->position + i];
        return FILE_RECREATE_READ_MANAGEMENT;
    }
    if (v->read(v->layout.data_lba + f->first - 2, 1, v->scratch) < 0) return -13;
    for (i = 0; i < count; ++i) destination[i] = v->scratch[f->position + i];
    f->position += count;
    return (file_s32)count;
}
#endif
