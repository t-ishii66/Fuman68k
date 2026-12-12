/* Original rename/move for closed entries or readonly open streams. */
#ifndef FUMAN_FILE_RENAME_H
#define FUMAN_FILE_RENAME_H
#include "directory_edit.h"
int file_rename_closed(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned char *access, unsigned short *locations,
    const unsigned char *unlinked, const char *old_path, const char *new_path);
/* Clean writable move only. Dirty pre-move and writes through moved streams
 * remain bounded refusals until the native shared-error dialogue is supported. */
int file_rename_live(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned char *access, unsigned short *locations,
    const unsigned char *unlinked, const unsigned char *dirty, unsigned char *moved,
    const char *old_path, const char *new_path);
#endif
