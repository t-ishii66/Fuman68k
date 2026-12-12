/* Original per-open dirty lifetime. Uses stable IDs, not descriptor indexes. */
#ifndef FUMAN_FILE_METADATA_H
#define FUMAN_FILE_METADATA_H
#include "file_stamp.h"
struct file_metadata {
    unsigned char dirty[FILE_DESCRIPTOR_COUNT + 1];
    unsigned char attributes[FILE_DESCRIPTOR_COUNT + 1];
    unsigned char unlinked[FILE_DESCRIPTOR_COUNT + 1];
};
void file_metadata_init(struct file_metadata *m);
void file_metadata_bind(struct file_metadata *m, struct file_handle *h, unsigned handle, unsigned attribute);
void file_metadata_mark(struct file_metadata *m, struct file_handle *h, unsigned handle);
void file_metadata_clear(struct file_metadata *m, struct file_handle *h, unsigned handle);
/* Before releasing a descriptor: publish dirty time on the first close after writing.
 * Caller must still release the descriptor when this returns an I/O error.
 * now() returns zero and a packed stamp, or a negative error without output.
 */
int file_metadata_close(struct file_metadata *m, struct write_session *s,
    struct file_volume *v, struct file_handle *h, const unsigned char *access,
    const unsigned short *locations, unsigned handle, int (*now)(unsigned *));
int file_metadata_close_named(struct file_metadata *m, struct write_session *s,
    struct file_volume *v, struct file_handle *h, const unsigned char *access,
    const unsigned short *locations, unsigned handle, int (*now)(unsigned *),
    const unsigned char name[11]);
int file_metadata_close_full_named(struct file_metadata *m, struct write_session *s,
    struct file_volume *v, struct file_handle *h, const unsigned char *access,
    const unsigned short *locations, unsigned handle, int (*now)(unsigned *),
    const unsigned char name[21]);
#endif
