/* Original per-open name snapshot, keyed by stable identity across DUP/CLOSE. */
#ifndef FUMAN_FILE_NAMES_H
#define FUMAN_FILE_NAMES_H
#include "file_core.h"
struct file_name_cache {
    unsigned char value[FILE_DESCRIPTOR_COUNT + 1][21];
    unsigned char moved[FILE_DESCRIPTOR_COUNT + 1];
};
static void file_name_cache_init(struct file_name_cache *cache)
{
    unsigned i, j;
    for (i = 0; i <= FILE_DESCRIPTOR_COUNT; ++i) {
        cache->moved[i] = 0;
        for (j = 0; j < 21; ++j) cache->value[i][j] = 0;
    }
}
static void file_name_cache_bind(struct file_name_cache *cache,
    struct file_handle *handles, unsigned handle, const unsigned char name[11])
{
    struct file_handle *f = file_lookup(handles, handle);
    unsigned i;
    if (!f || f->first == FILE_DEVICE || f->used > FILE_DESCRIPTOR_COUNT) return;
    cache->moved[f->used] = 0;
    for (i = 0; i < 11; ++i) cache->value[f->used][i] = name[i];
    for (i = 11; i < 21; ++i) cache->value[f->used][i] = 0;
}
/* Compact physical name: first11, then entry12..21. */
static void file_name_cache_bind_entry(struct file_name_cache *cache,
    struct file_handle *handles, unsigned handle, const unsigned char entry[32])
{
    struct file_handle *f = file_lookup(handles,handle);unsigned i;
    file_name_cache_bind(cache,handles,handle,entry);
    if (!f || f->first == FILE_DEVICE || f->used > FILE_DESCRIPTOR_COUNT) return;
    for (i = 0; i < 10; ++i) cache->value[f->used][11+i] = entry[12+i];
}
static void file_name_cache_bind_path(struct file_name_cache *cache,
    struct file_handle *handles, unsigned handle, const char *path)
{
    const char *leaf = path;
    unsigned char name[32];
    leaf = human_path_leaf(path);
    if (human_name_parse_entry(leaf, name)) file_name_cache_bind_entry(cache, handles, handle, name);
}
/* A successful replacement can keep a slot/name while changing its first.
 * Mark other open snapshots stale without rebinding their data allocation. */
static inline void file_name_cache_created(struct file_name_cache *cache,
    struct file_handle *handles, const unsigned short *locations, unsigned handle)
{
    struct file_handle *created = file_lookup(handles, handle);
    unsigned i;
    if (!created || created->first == FILE_DEVICE || created->used > FILE_DESCRIPTOR_COUNT ||
        !locations[created->used]) return;
    for (i = 0; i < FILE_DESCRIPTOR_COUNT; ++i) {
        struct file_handle *old = file_lookup(handles, i);
        if (old && old->used <= FILE_DESCRIPTOR_COUNT && old->used != created->used &&
            locations[old->used] == locations[created->used] && old->first != created->first)
            cache->moved[old->used] = 1;
    }
}
#endif
