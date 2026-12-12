/* Independently observed default local-volume LOCK rejection policy.
 * This is not an active range-lock table or network-driver implementation. */
#ifndef FUMAN_FILE_LOCK_H
#define FUMAN_FILE_LOCK_H
#include "file_core.h"
static inline int file_lock_result(struct file_handle *handles, unsigned handle)
{
    handle &= 65535U;
    /* Public reference's default LOCK descriptor boundary, separately from
     * our currently smaller allocation table: closed 17/18 still return -6. */
    if (handle >= 19U) return -4;
    return file_lookup(handles,handle) ? -14 : -6;
}
#endif
