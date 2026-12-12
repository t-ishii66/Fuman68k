/* Original exact-byte CHMOD over directory entries, including volume entries. */
#ifndef FUMAN_FILE_ATTRIBUTE_H
#define FUMAN_FILE_ATTRIBUTE_H
#include "directory_edit.h"
int file_attribute_query(const struct file_volume *v, const char *path);
int file_attribute_set(struct write_session *s, struct file_volume *v,
    const char *path, unsigned attribute);
#endif
