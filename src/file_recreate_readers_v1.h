/* Independent live CREATE ownership policy. */
#ifndef FUMAN_FILE_RECREATE_READERS_V1_H
#define FUMAN_FILE_RECREATE_READERS_V1_H
#include "file_core.h"
/* 0=no owner, 1=existing single/empty reuse policy, 2=readonly multi release.
 * A readonly public handle cannot WRITE or set FILEDATE, hence is clean. */
static inline int file_recreate_readers_policy(struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, const unsigned char *unlinked,
    unsigned short location, const struct file_handle *previous, unsigned attribute)
{
    unsigned i;
    int policy = 0;
    for (i = 0; i < FILE_DESCRIPTOR_COUNT; ++i) {
        const struct file_handle *f;
        unsigned id = handles[i].used;
        if (!id) continue;
        if (id > FILE_DESCRIPTOR_COUNT) return -12;
        if (locations[id] != location) continue;
        f = file_lookup(handles, i);
        if (!unlinked || !f || f->used != id || unlinked[id] ||
            f->size != previous->size || f->first != previous->first ||
            (attribute & 0x18)) return -12;
        if (previous->first && fat12_next(v->fat, previous->first) < 0xff8) {
            if (access[id] != 0 || previous->size <= 1024 ||
                !file_chain_exact_valid(v, previous)) return -12;
            policy = 2;
        } else policy = 1;
    }
    return policy;
}
#endif
