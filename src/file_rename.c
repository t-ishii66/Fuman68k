#include "file_rename.h"
static const char *leaf(const char *path)
{
    const char *last = path;
    last = human_path_leaf(path);
    return last;
}
static int rename_entry(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned char *access, unsigned short *locations,
    const unsigned char *unlinked, const unsigned char *dirty, unsigned char *moved,
    const char *old_path, const char *new_path)
{
    struct directory_slot source, target;
    unsigned char old[32], vacant[32], replacement[32];
    const char *old_leaf = leaf(old_path), *new_leaf = leaf(new_path);
    unsigned i, location, same_parent = old_leaf - old_path == new_leaf - new_path;
    int status, full;
    if (!v->mounted || !s->writer.ready || s->error || s->writer.locked) return -13;
    status = directory_edit_locate(v, old_path, &source, old);
    if (status == -13) return write_session_fail_io(s, v, status), -13;
    if (status) return status == -23 ? -2 : status;
    if (!source.exists) return -2;
    if (old[11] & 9) return -19;
    if (same_parent && !human_name_equal_field((const unsigned char *)old_path,
        (const unsigned char *)new_path,(unsigned)(old_leaf-old_path))) same_parent = 0;
    if (!same_parent && (old[11] & 16)) return -19;
    status = directory_edit_locate(v, new_path, &target, vacant);
    if (status == -13) return write_session_fail_io(s, v, status), -13;
    full = status == -23;
    if (full) target.exists = 0;
    else if (status) return status;
    if (target.exists &&
        (source.lba != target.lba || source.offset != target.offset)) return -22;
    location = source.lba * 32 + source.offset / 32 + 1;
    for (i = 0; i < FILE_DESCRIPTOR_COUNT; ++i)
        if (handles[i].used && locations[handles[i].used] == location &&
            (!unlinked || !unlinked[handles[i].used]) && access[handles[i].used] != 0 && !same_parent &&
            (!dirty || !moved)) return -12;
    for (i = 0; i < 32; ++i) replacement[i] = old[i];
    if (!human_name_parse_entry(new_leaf, replacement)) return -2;
    if (target.exists) {
        /* Case-only rename updates the existing slot without moving storage. */
        for (i = 0; i < 22 && old[i] == replacement[i]; ++i) {}
        if (i == 22) return 0;
        return directory_edit_commit(s, v, &source, old, replacement);
    }
    if (same_parent) return directory_edit_commit(s, v, &source, old, replacement);
    if (full) {
        status = directory_edit_extend(s, v, new_path, &target, vacant);
        if (status) return status;
    }
    status = directory_edit_commit(s, v, &target, vacant, replacement);
    if (status) return status;
    for (i = 0; i < 32; ++i) replacement[i] = old[i];
    replacement[0] = 0xe5;
    status = directory_edit_commit(s, v, &source, old, replacement);
    if (!status)
        for (i = 0; i < FILE_DESCRIPTOR_COUNT; ++i)
            if (handles[i].used && locations[handles[i].used] == location &&
                (!unlinked || !unlinked[handles[i].used]))
            {
                locations[handles[i].used] = target.lba * 32 + target.offset / 32 + 1;
                if (moved) moved[handles[i].used] = 1;
            }
    return status;
}

int file_rename_closed(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned char *access, unsigned short *locations,
    const unsigned char *unlinked, const char *old_path, const char *new_path)
{
    return rename_entry(s, v, handles, access, locations, unlinked, 0, 0, old_path, new_path);
}
int file_rename_live(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned char *access, unsigned short *locations,
    const unsigned char *unlinked, const unsigned char *dirty, unsigned char *moved,
    const char *old_path, const char *new_path)
{
    return rename_entry(s, v, handles, access, locations, unlinked, dirty, moved, old_path, new_path);
}
