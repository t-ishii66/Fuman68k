/* Original bounded single-cluster reservation ledger, not a DOS policy.
 * While pending, this ledger exclusively owns FAT mutation: callers must flush
 * before any other FAT writer operation or mount. Data initialization and
 * directory publication are separate caller responsibilities.
 */
#ifndef FUMAN_PENDING_FAT_H
#define FUMAN_PENDING_FAT_H
#include "write_session.h"
struct pending_fat_item { unsigned short tail, head, previous, hint_before; };
struct pending_fat {
    struct pending_fat_item *items;
    unsigned count, capacity;
};
void pending_fat_init(struct pending_fat *p, struct pending_fat_item *items,
    unsigned capacity);
int pending_fat_reserve(struct pending_fat *p, struct write_session *s,
    struct file_volume *v, unsigned short tail, unsigned short *first);
/* Replay the reservations through the existing physical FAT/journal writer.
 * Failure invalidates the volume, retains the ledger and disallows retries.
 */
int pending_fat_flush(struct pending_fat *p, struct write_session *s,
    struct file_volume *v);
#endif
