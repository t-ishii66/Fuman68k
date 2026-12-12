/* Original MKDIR/RMDIR on normalized ASCII 8.3 paths. */
#ifndef FUMAN_DIRECTORY_LIFECYCLE_H
#define FUMAN_DIRECTORY_LIFECYCLE_H
#include "directory_edit.h"
int directory_make(struct write_session *s, struct file_volume *v,
    const char *path, file_u32 stamp);
int directory_remove(struct write_session *s, struct file_volume *v,
    const char *path, const char *physical_current);
#endif
