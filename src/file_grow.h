/* Original ordinary-file WRITE dispatcher: in-place writes and bounded growth. */
#ifndef FUMAN_FILE_GROW_H
#define FUMAN_FILE_GROW_H
#include "directory_edit.h"
#include "file_inplace.h"
int file_grow_write(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle,
    const unsigned char *source, unsigned count);
#endif
