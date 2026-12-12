/* Bounded public D1/R2/regular/M1 profiles; no directory publication or DOS dialogue here. */
#ifndef FUMAN_FILE_DEFERRED_H
#define FUMAN_FILE_DEFERRED_H
#include "file_writeback.h"
#include "file_delete.h"
#define FILE_DEFERRED_FULL (-65537)
#define FILE_DEFERRED_SKIP (-65538)
/* Existing exact-chain, one/two-sector overwrites including measured second-sector
 * profiles; SKIP leaves allocation/larger-transfer paths available. */
int file_deferred_regular_write(struct write_session *s, struct file_volume *v,
    struct sector_writeback *data, struct file_handle *f, unsigned short location,
    const unsigned char name[11], const unsigned char *source, unsigned count);
int file_deferred_renamed_write(struct write_session *s, struct file_volume *v,
    struct sector_writeback *data, struct file_handle *f, unsigned short location,
    const unsigned char name[11], const unsigned char *source, unsigned count);
int file_deferred_moved_write(struct write_session *s, struct file_volume *v,
    struct sector_writeback *data, struct file_handle *f, unsigned short location,
    const unsigned char name[11], const unsigned char *source, unsigned count);
int file_deferred_unlinked_write(struct write_session *s, struct file_volume *v,
    struct sector_writeback *data, struct pending_fat *pending,
    struct file_handle *f, unsigned short location, const unsigned char name[11],
    const unsigned char *source, unsigned count);
#endif
