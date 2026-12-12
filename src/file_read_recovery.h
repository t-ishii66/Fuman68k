/* Independent zero-block state after public disk-error Ignore. */
#ifndef FUMAN_FILE_READ_RECOVERY_H
#define FUMAN_FILE_READ_RECOVERY_H
#include "file_core.h"
struct file_read_recovery {
    file_u32 ignored_sector[FILE_DESCRIPTOR_COUNT + 1];
};
static inline void file_read_recovery_reset(struct file_read_recovery *state)
{
    unsigned i;
    for (i = 0; i <= FILE_DESCRIPTOR_COUNT; ++i) state->ignored_sector[i] = 0;
}
static inline void file_read_recovery_bind(struct file_read_recovery *state,
    const struct file_handle *f)
{
    if (f && f->used && f->used <= FILE_DESCRIPTOR_COUNT) state->ignored_sector[f->used] = 0;
}
static inline void file_read_recovery_mark(struct file_read_recovery *state,
    const struct file_handle *f)
{
    if (f && f->used && f->used <= FILE_DESCRIPTOR_COUNT && f->first != FILE_DEVICE)
        state->ignored_sector[f->used] = (f->position >> 10) + 1;
}
static inline unsigned file_read_recovery_read(struct file_read_recovery *state,
    struct file_handle *f, unsigned char *destination, unsigned count)
{
    unsigned i, length;
    if (!f || !f->used || f->used > FILE_DESCRIPTOR_COUNT || !destination || !count ||
        f->first == FILE_DEVICE || f->position >= f->size ||
        state->ignored_sector[f->used] != (f->position >> 10) + 1) return 0;
    length = 1024 - (f->position & 1023);
    if (length > count) length = count;
    if (length > f->size - f->position) length = f->size - f->position;
    for (i = 0; i < length; ++i) destination[i] = 0;
    f->position += length;
    return length;
}
#endif
