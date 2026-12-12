#include "directory_lifecycle.h"
static void put_word(unsigned char *p, unsigned value)
{
    p[0] = (unsigned char)value; p[1] = (unsigned char)(value >> 8);
}
static void init_entry(unsigned char *entry, unsigned short first, file_u32 stamp)
{
    unsigned i;
    for (i = 0; i < 32; ++i) entry[i] = 0;
    for (i = 0; i < 11; ++i) entry[i] = ' ';
    entry[11] = 0x10;
    for (i = 0; i < 4; ++i) entry[22 + i] = (unsigned char)(stamp >> (8 * i));
    put_word(entry + 26, first);
}
int directory_make(struct write_session *s, struct file_volume *v,
    const char *path, file_u32 stamp)
{
    struct directory_slot slot;
    unsigned char old[32], replacement[32];
    const char *leaf = path;
    unsigned short first, parent;
    unsigned i;
    int status, full;
    if (!v->mounted || !s->writer.ready || s->error || s->writer.locked) return -13;
    status = directory_edit_locate(v, path, &slot, old);
    if (status == -13) return write_session_fail_io(s, v, status), -13;
    full = status == -23;
    if (status && !full) return status;
    if (!full && slot.exists) return -20;
    status = directory_edit_parent(v, path, &parent);
    if (status == -13) return write_session_fail_io(s, v, status), -13;
    if (status) return status;
    leaf = human_path_leaf(path);
    init_entry(replacement, 0, stamp);
    if (!human_name_parse_entry(leaf, replacement)) return -2;
    if (full) {
        status = directory_edit_extend(s, v, path, &slot, old);
        if (status) return status;
    }
    status = write_session_reserve(s, v, 1, 0, &first);
    if (status) return status == FAT_CHANGE_FULL ? -23 : -13;
    for (i = 0; i < 1024; ++i) v->scratch[i] = 0;
    init_entry(v->scratch, first, stamp); v->scratch[0] = '.';
    init_entry(v->scratch + 32, parent, stamp);
    v->scratch[32] = v->scratch[33] = '.';
    status = s->writer.write(v->layout.data_lba + first - 2, 1, v->scratch);
    if (status) return write_session_fail_io(s, v, status), -13;
    put_word(replacement + 26, first);
    return directory_edit_commit(s, v, &slot, old, replacement);
}
static int same_path(const char *a, const char *b)
{
    while (*a || *b) {
        unsigned char x = *a++, y = *b++;
        if (x >= 'a' && x <= 'z') x -= 32;
        if (y >= 'a' && y <= 'z') y -= 32;
        if (x != y) return 0;
    }
    return 1;
}
static int dot_entry(const unsigned char *e)
{
    unsigned i = 1;
    if (e[0] != '.' || !(e[11] & 0x10)) return 0;
    if (e[1] == '.') i = 2;
    for (; i < 11; ++i) if (e[i] != ' ') return 0;
    return 1;
}
static int empty_directory(struct write_session *s, struct file_volume *v,
    unsigned short first)
{
    struct directory_reader r;
    unsigned short cluster = first;
    r.layout = &v->layout; r.root = v->root; r.fat = v->fat;
    r.scratch = v->scratch; r.read = v->read;
    if (!directory_chain_valid(&r, first)) return -13;
    do {
        unsigned i;
        int status = v->read(v->layout.data_lba + cluster - 2, 1, v->scratch);
        if (status < 0) return write_session_fail_io(s, v, status), -13;
        for (i = 0; i < 1024; i += 32) {
            const unsigned char *e = v->scratch + i;
            if (!e[0]) return 0;
            if (e[0] != 0xe5 && !dot_entry(e)) return -21;
        }
        cluster = fat12_next(v->fat, cluster);
    } while (cluster < 0xff8);
    return 0;
}
int directory_remove(struct write_session *s, struct file_volume *v,
    const char *path, const char *physical_current)
{
    struct directory_slot slot;
    unsigned char old[32], replacement[32];
    unsigned short first;
    unsigned i;
    int status;
    if (!*path) return -13;
    if (!v->mounted || !s->writer.ready || s->error || s->writer.locked) return -13;
    status = directory_edit_locate(v, path, &slot, old);
    if (status == -13) return write_session_fail_io(s, v, status), -13;
    if (status) return status == -23 ? -2 : status;
    if (!slot.exists) return -2;
    if (!(old[11] & 0x10)) return -3;
    if (old[11] & 9) return -19;
    if (same_path(path, physical_current)) return -16;
    first = fat_le16(old + 26);
    status = empty_directory(s, v, first);
    if (status) return status;
    for (i = 0; i < 32; ++i) replacement[i] = old[i];
    replacement[0] = 0xe5;
    status = directory_edit_commit(s, v, &slot, old, replacement);
    if (status) return status;
    return write_session_release(s, v, first) ? -13 : 0;
}
