/* Original bounded empty-file CREATE. Caller prepares the write session first. */
#ifndef FUMAN_FILE_CREATE_H
#define FUMAN_FILE_CREATE_H
#include "directory_edit.h"
#include "process_files.h"
int file_create_empty(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, struct file_ownership *ownership,
    unsigned char *access, unsigned short *locations,
    const char *path, unsigned attribute, file_u32 stamp);
/* Preserve a reused first cluster while an unlinked open still references it. */
int file_create_live(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, struct file_ownership *ownership,
    unsigned char *access, unsigned short *locations, const unsigned char *unlinked,
    const char *path, unsigned attribute, file_u32 stamp);
/* NEWFILE rejects any existing leaf before allocation, attributes or live-state changes. */
int file_create_exclusive(struct write_session *s, struct file_volume *v,
    struct file_handle *handles, struct file_ownership *ownership,
    unsigned char *access, unsigned short *locations, const unsigned char *unlinked,
    const char *path, unsigned attribute, file_u32 stamp);
#endif
