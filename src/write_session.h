/* Original volume-lifetime bridge between read-only FS and FAT writer. */
#ifndef FUMAN_WRITE_SESSION_H
#define FUMAN_WRITE_SESSION_H
#include "file_core.h"
#include "fat_write.h"
struct write_session {
    struct fat_writer writer;
    int attempted, error;
};
void write_session_init(struct write_session *s);
int write_session_fail_io(struct write_session *s, struct file_volume *v, int io_error);
int write_session_blocked(const struct write_session *s);
int write_session_prepare(struct write_session *s, struct file_volume *v,
    const unsigned char *boot, unsigned char *mirror, unsigned char *work,
    int (*write)(unsigned long, unsigned long, const unsigned char *));
int write_session_reserve(struct write_session *s, struct file_volume *v,
    unsigned long count, unsigned short tail, unsigned short *first);
int write_session_release(struct write_session *s, struct file_volume *v,
    unsigned short first);
int write_session_shorten(struct write_session *s, struct file_volume *v,
    unsigned short first, unsigned long keep);
#endif
