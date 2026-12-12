#include "file_writeback.h"
int file_writeback_flush(struct sector_writeback *data, struct pending_fat *fat,
    struct write_session *session, struct file_volume *volume)
{
    unsigned i, pending = fat->count != 0;
    if (write_session_blocked(session) || !volume->mounted) return -13;
    for (i = 0; i < data->capacity; ++i) if (data->slots[i].dirty) pending = 1;
    if (pending && (!session->writer.ready || session->writer.locked ||
                    session->writer.current != volume->fat)) {
        write_session_fail_io(session, volume, -13); return -13;
    }
    /* Preserve the data failure latch even if no allocation was deferred.
     * A read-only close with empty buffers does not require a FAT mount.
     */
    if (sector_writeback_flush(data)) {
        write_session_fail_io(session, volume, -13); return -13;
    }
    if (fat->count && pending_fat_flush(fat, session, volume)) {
        if (!write_session_blocked(session)) write_session_fail_io(session, volume, -13);
        return -13;
    }
    return 0;
}
