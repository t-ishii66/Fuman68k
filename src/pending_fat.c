#include "pending_fat.h"
void pending_fat_init(struct pending_fat *p, struct pending_fat_item *items,
    unsigned capacity)
{
    p->items = items; p->count = 0; p->capacity = capacity;
}
static int available(struct write_session *s, struct file_volume *v)
{
    return v->mounted && !write_session_blocked(s) && s->writer.ready &&
        !s->writer.locked && s->writer.current == v->fat;
}
int pending_fat_reserve(struct pending_fat *p, struct write_session *s,
    struct file_volume *v, unsigned short tail, unsigned short *first)
{
    unsigned short head, previous, hint;
    int status;
    if (!available(s, v)) return FAT_CHANGE_LOCKED;
    if (!first) return FAT_CHANGE_INVALID;
    if (p->count >= p->capacity) return FAT_CHANGE_FULL;
    if (tail && (tail < 2 || tail > v->layout.cluster_limit)) return FAT_CHANGE_CHAIN;
    previous = tail ? fat12_next(v->fat, tail) : 0;
    hint = fat_writer_allocation_hint(&s->writer);
    status = fat_writer_reserve_memory(&s->writer, 1, tail, &head);
    if (status) return status;
    p->items[p->count].tail = tail; p->items[p->count].head = head;
    p->items[p->count].previous = previous;
    p->items[p->count].hint_before = hint; ++p->count;
    *first = head;
    return 0;
}
static int fail(struct write_session *s, struct file_volume *v)
{
    return write_session_fail_io(s, v, -13);
}
int pending_fat_flush(struct pending_fat *p, struct write_session *s,
    struct file_volume *v)
{
    unsigned i, j;
    unsigned long bytes = (unsigned long)v->layout.fat_sectors * 1024;
    if (!available(s, v)) return FAT_CHANGE_LOCKED;
    if (p->count > p->capacity) return fail(s, v);
    /* Verify the final staged graph before restoring the physical baseline.
     * A later append can turn an earlier reserved head into another tail.
     */
    for (i = 0; i < p->count; ++i) {
        const struct pending_fat_item *item = p->items + i;
        unsigned short next = 0xfff;
        if (item->head < 2 || item->head > v->layout.cluster_limit ||
            (item->tail && (item->tail < 2 || item->tail > v->layout.cluster_limit ||
             fat12_next(v->fat, item->tail) != item->head))) return fail(s, v);
        for (j = i + 1; j < p->count; ++j)
            if (p->items[j].tail == item->head) next = p->items[j].head;
        if (fat12_next(v->fat, item->head) != next) return fail(s, v);
    }
    /* Undo in reverse order, then replay in order. The ordinary writer sees
     * its actual baseline and retains its existing journal prepare/commit.
     */
    for (i = p->count; i; --i) {
        const struct pending_fat_item *item = p->items + i - 1;
        if (fat12_store(s->writer.current, bytes, v->layout.cluster_limit, item->head, 0) ||
            (item->tail && fat12_store(s->writer.current, bytes, v->layout.cluster_limit,
                                       item->tail, item->previous))) return fail(s, v);
    }
    if (p->count) fat_writer_restore_hint(&s->writer, p->items[0].hint_before);
    for (i = 0; i < p->count; ++i) {
        unsigned short head = 0;
        int status = write_session_reserve(s, v, 1, p->items[i].tail, &head);
        if (status) return write_session_blocked(s) ? status : fail(s, v);
        if (head != p->items[i].head) return fail(s, v);
    }
    p->count = 0;
    return 0;
}
