/* Original WRITE(0) truncation, using a prepared volume-lifetime writer. */
#ifndef FUMAN_FILE_TRUNCATE_H
#define FUMAN_FILE_TRUNCATE_H
#include "directory_edit.h"
int file_truncate(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle);
#endif
