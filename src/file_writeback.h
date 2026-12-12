/* Original flush ordering for deferred data and FAT. DOS lifetime and
 * per-open directory publication remain the caller's responsibility.
 */
#ifndef FUMAN_FILE_WRITEBACK_H
#define FUMAN_FILE_WRITEBACK_H
#include "sector_writeback.h"
#include "pending_fat.h"
int file_writeback_flush(struct sector_writeback *data, struct pending_fat *fat,
    struct write_session *session, struct file_volume *volume);
#endif
