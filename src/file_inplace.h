/* Original, bounded existing-file writes. No allocation/truncation yet. */
#ifndef FUMAN_FILE_INPLACE_H
#define FUMAN_FILE_INPLACE_H
#include "write_session.h"
/* Stable open IDs survive descriptor migration on CLOSE/DUP2. */
int file_inplace_check(struct file_volume *v, struct file_handle *handles,
    const unsigned char *access, unsigned handle, unsigned count);
int file_inplace_write(struct write_session *session, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access, unsigned handle,
    const unsigned char *source, unsigned count);
#endif
