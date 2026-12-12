/* Original packed-FAT timestamp update over an existing directory entry. */
#ifndef FUMAN_FILE_STAMP_H
#define FUMAN_FILE_STAMP_H
#include "directory_edit.h"
int file_stamp_set(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations,
    unsigned handle, file_u32 stamp);
/* Internal publication can preserve a zero timestamp and optionally restore
 * the attribute byte cached by an open file (-1 keeps the current byte). */
int file_stamp_commit(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle, file_u32 stamp, int attribute);
/* Optional original 8.3 name is published only with the same validated physical
 * stream, for public dirty-CLOSE behavior after same-parent live RENAME. */
int file_stamp_commit_named(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle, file_u32 stamp,
    int attribute, const unsigned char name[11]);
/* Full compact physical name restores the 10 extended base bytes as well. */
int file_stamp_commit_full_named(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned handle, file_u32 stamp,
    int attribute, const unsigned char name[21]);
#endif
