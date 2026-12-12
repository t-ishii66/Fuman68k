#include "directory_edit.h"
static void copy_entry(unsigned char *out, const unsigned char *in)
{
    unsigned i;
    for (i = 0; i < 32; ++i) out[i] = in[i];
}
static int scan_slots(const struct file_volume *v, unsigned short first,
    const unsigned char name[11], struct directory_slot *slot, unsigned char entry[32])
{
    struct directory_reader r;
    struct directory_slot free_slot;
    unsigned char free_entry[32];
    unsigned short cluster = first;
    unsigned long sector = 0;
    int available = 0;
    r.layout = &v->layout; r.root = v->root; r.fat = v->fat;
    r.scratch = v->scratch; r.read = v->read;
    if (first && !directory_chain_valid(&r, first)) return -13;
    do {
        unsigned i, count = 32;
        unsigned long lba = first ? v->layout.data_lba + cluster - 2 : v->layout.root_lba + sector;
        const unsigned char *data;
        if (first) {
            if (v->read(lba, 1, v->scratch) < 0) return -13;
            data = v->scratch;
        } else {
            data = v->root + sector * 1024;
            if (count > v->layout.root_entries - sector * 32)
                count = v->layout.root_entries - sector * 32;
        }
        for (i = 0; i < count; ++i) {
            const unsigned char *e = data + i * 32;
            if (!e[0] || e[0] == 0xe5) {
                if (!available) {
                    free_slot.lba = lba; free_slot.offset = i * 32;
                    free_slot.exists = 0;
                    free_slot.successor = 0;
                    if (i + 1 < count) free_slot.successor = lba * 32 + i + 1;
                    else if (!first && sector + 1 < v->layout.root_sectors)
                        free_slot.successor = (lba + 1) * 32;
                    else if (first && fat12_next(v->fat, cluster) < 0xff8)
                        free_slot.successor = (v->layout.data_lba + fat12_next(v->fat, cluster) - 2) * 32;
                    copy_entry(free_entry, e); available = 1;
                }
                if (!e[0]) goto absent;
                continue;
            }
            /* Ordinary lookup retains the first matching physical entry. */
            if (!name) continue;
            if (human_name_key_equal(e,name)) {
                slot->lba = lba; slot->offset = i * 32; slot->exists = 1; slot->successor = 0;
                copy_entry(entry, e); return 0;
            }
        }
        if (first) cluster = fat12_next(v->fat, cluster);
        else ++sector;
    } while (first ? cluster < 0xff8 : sector < v->layout.root_sectors);
absent:
    if (!available) return -23;
    *slot = free_slot; copy_entry(entry, free_entry); return 0;
}
static int locate_mode(const struct file_volume *v, const char *path,
    int fresh,
    struct directory_slot *slot, unsigned char entry[32])
{
    unsigned short first = 0;
    unsigned length;
    struct directory_reader r;
    if (!v->mounted || !v->root || !v->fat || !v->scratch || !v->read) return -13;
    for (length = 0; length < 256 && path[length]; ++length) {}
    if (length == 256) return -3;
    r.layout = &v->layout; r.root = v->root; r.fat = v->fat;
    r.scratch = v->scratch; r.read = v->read;
    for (;;) {
        unsigned char name[11];
        const char *next;
        const unsigned char *parent;
        int kind = human_parent_component(path, name, &next, 0), status;
        if (!kind) return -2;
        if (kind == 1) return scan_slots(v, first, fresh ? 0 : name, slot, entry);
        status = directory_find_mode(&r, first, name, 0x08, &parent, 1);
        if (status) return status == -2 ? -3 : status;
        if (!(parent[11] & 0x10)) return -3;
        first = fat_le16(parent + 26);
        if (first < 2 || first > v->layout.cluster_limit || !*next) return -13;
        path = next;
    }
}
int directory_edit_locate(const struct file_volume *v, const char *path,
    struct directory_slot *slot, unsigned char entry[32])
{ return locate_mode(v, path, 0, slot, entry); }
int directory_edit_locate_new(const struct file_volume *v, const char *path,
    struct directory_slot *slot, unsigned char entry[32])
{ return locate_mode(v, path, 1, slot, entry); }
int directory_edit_commit(struct write_session *s, struct file_volume *v,
    const struct directory_slot *slot, const unsigned char expected[32],
    const unsigned char replacement[32])
{
    unsigned i;
    int result;
    unsigned long end = v->layout.data_lba + v->layout.cluster_limit - 1;
    if (!v->mounted || !s->writer.ready || s->error || s->writer.locked) return -13;
    if (slot->offset > 992 || (slot->offset & 31) ||
        slot->lba < v->layout.root_lba || slot->lba >= end) return -13;
    if (slot->lba < v->layout.data_lba &&
        (slot->lba - v->layout.root_lba) * 32 + slot->offset / 32 >= v->layout.root_entries) return -13;
    if (slot->successor && (slot->successor / 32 < v->layout.root_lba ||
        slot->successor / 32 >= end || slot->successor == slot->lba * 32 + slot->offset / 32)) return -13;
    result = v->read(slot->lba, 1, v->scratch);
    if (result < 0) return write_session_fail_io(s, v, result), -13;
    for (i = 0; i < 32; ++i)
        if (v->scratch[slot->offset + i] != expected[i]) {
            write_session_fail_io(s, v, -13);
            return -13;
        }
    if (!expected[0] && replacement[0] && replacement[0] != 0xe5 && slot->successor) {
        unsigned long next_lba = slot->successor / 32;
        unsigned next_offset = (slot->successor % 32) * 32;
        if (next_lba != slot->lba) {
            result = v->read(next_lba, 1, v->scratch);
            if (result < 0) return write_session_fail_io(s, v, result), -13;
        }
        v->scratch[next_offset] = 0;
        if (next_lba != slot->lba) {
            result = s->writer.write(next_lba, 1, v->scratch);
            if (result) return write_session_fail_io(s, v, result), -13;
            if (next_lba < v->layout.data_lba)
                ((unsigned char *)v->root)[(next_lba - v->layout.root_lba) * 1024 + next_offset] = 0;
            result = v->read(slot->lba, 1, v->scratch);
            if (result < 0) return write_session_fail_io(s, v, result), -13;
            for (i = 0; i < 32; ++i)
                if (v->scratch[slot->offset + i] != expected[i])
                    return write_session_fail_io(s, v, -13), -13;
        }
    }
    copy_entry(v->scratch + slot->offset, replacement);
    result = s->writer.write(slot->lba, 1, v->scratch);
    if (result) return write_session_fail_io(s, v, result), -13;
    if (slot->lba < v->layout.data_lba) {
        unsigned char *cached = (unsigned char *)v->root +
            (slot->lba - v->layout.root_lba) * 1024 + slot->offset;
        copy_entry(cached, replacement);
        if (!expected[0] && replacement[0] && replacement[0] != 0xe5 &&
            slot->successor && slot->successor / 32 == slot->lba)
            ((unsigned char *)v->root)[(slot->lba - v->layout.root_lba) * 1024 + (slot->successor % 32) * 32] = 0;
    }
    return 0;
}

int directory_edit_parent(const struct file_volume *v, const char *path,
    unsigned short *first)
{
    char parent[256];
    const unsigned char *entry;
    unsigned i, length = 0;
    int status;
    for (i = 0; path[i]; ++i) {
        if (i >= sizeof(parent) - 1) return -3;
        if (human_name_lead((unsigned char)path[i]) && path[i+1]) ++i;
        else if (path[i] == '\\') length = i;
    }
    *first = 0;
    if (!length) return 0;
    for (i = 0; i < length; ++i) parent[i] = path[i];
    parent[length] = 0;
    status = file_find_mode(v, parent, &entry, 1);
    if (status) return status == -2 ? -3 : status;
    if (!(entry[11] & 0x10)) return -3;
    *first = fat_le16(entry + 26);
    return *first >= 2 && *first <= v->layout.cluster_limit ? 0 : -13;
}

static int extend_mode(struct write_session *s, struct file_volume *v,
    const char *path, int fresh, struct directory_slot *slot, unsigned char entry[32])
{
    struct directory_reader r;
    unsigned short parent, tail, candidate, allocated;
    unsigned i;
    int status;
    if (!v->mounted || !s->writer.ready || s->error || s->writer.locked) return -13;
    status = locate_mode(v, path, fresh, slot, entry);
    if (status == -13) return write_session_fail_io(s, v, status), -13;
    if (status != -23) return status;
    status = directory_edit_parent(v, path, &parent);
    if (status == -13) return write_session_fail_io(s, v, status), -13;
    if (status) return status;
    if (!parent) return -23; /* Fixed root has no extension chain. */
    r.layout = &v->layout; r.root = v->root; r.fat = v->fat;
    r.scratch = v->scratch; r.read = v->read;
    if (!directory_chain_valid(&r, parent)) return -13;
    tail = parent;
    while (fat12_next(v->fat, tail) < 0xff8) tail = fat12_next(v->fat, tail);
    candidate = fat_writer_next_free(&s->writer);
    if (!candidate) return -23;
    /* Single-threaded synchronous FS: the same FAT snapshot chooses candidate
     * here and in reserve. Initialize before linking a previously full parent,
     * so that no published directory chain can expose stale free-sector bytes. */
    for (i = 0; i < 1024; ++i) v->scratch[i] = 0;
    status = s->writer.write(v->layout.data_lba + candidate - 2, 1, v->scratch);
    if (status) return write_session_fail_io(s, v, status), -13;
    status = write_session_reserve(s, v, 1, tail, &allocated);
    if (status) return status == FAT_CHANGE_FULL ? -23 : -13;
    if (allocated != candidate) return write_session_fail_io(s, v, -13), -13;
    slot->lba = v->layout.data_lba + allocated - 2;
    slot->offset = 0; slot->exists = 0;
    slot->successor = slot->lba * 32 + 1;
    for (i = 0; i < 32; ++i) entry[i] = 0;
    return 0;
}

int directory_edit_extend(struct write_session *s, struct file_volume *v,
    const char *path, struct directory_slot *slot, unsigned char entry[32])
{ return extend_mode(s, v, path, 0, slot, entry); }
int directory_edit_extend_new(struct write_session *s, struct file_volume *v,
    const char *path, struct directory_slot *slot, unsigned char entry[32])
{ return extend_mode(s, v, path, 1, slot, entry); }

int directory_edit_locate_open(const struct file_volume *v, const char *path,
    unsigned short cursor, struct directory_slot *slot, unsigned char entry[32])
{
    struct directory_reader r;
    struct directory_slot fallback;
    unsigned char name[11], saved[32];
    unsigned short first, cluster;
    unsigned long sector = 0;
    const char *leaf = path;
    unsigned length;
    int status, found = 0, seen = !cursor;
    if (!v->mounted || !v->root || !v->fat || !v->scratch || !v->read) return -13;
    for (length = 0; length < 256 && path[length]; ++length) {}
    if (length == 256) return -3;
    leaf = human_path_leaf(path);
    if (!human_name_parse_key(leaf, name)) return -2;
    status = directory_edit_parent(v, path, &first);
    if (status) return status;
    r.layout = &v->layout; r.root = v->root; r.fat = v->fat;
    r.scratch = v->scratch; r.read = v->read;
    if (first && !directory_chain_valid(&r, first)) return -13;
    cluster = first;
    do {
        unsigned i, count = 32;
        unsigned long lba = first ? v->layout.data_lba + cluster - 2 : v->layout.root_lba + sector;
        const unsigned char *data;
        if (first) {
            if (v->read(lba, 1, v->scratch) < 0) return -13;
            data = v->scratch;
        } else {
            data = v->root + sector * 1024;
            if (count > v->layout.root_entries - sector * 32)
                count = v->layout.root_entries - sector * 32;
        }
        for (i = 0; i < count; ++i) {
            const unsigned char *e = data + i * 32;
            if (lba * 32 + i + 1 == cursor) seen = 1;
            if (!e[0]) goto finished;
            if (e[0] == 0xe5) continue;
            if (!human_name_key_equal(e,name)) continue;
            if (seen || !found) {
                fallback.lba = lba; fallback.offset = i * 32;
                fallback.exists = 1; fallback.successor = 0;
                copy_entry(saved, e); found = 1;
                if (seen) goto finished;
            }
        }
        if (first) cluster = fat12_next(v->fat, cluster);
        else ++sector;
    } while (first ? cluster < 0xff8 : sector < v->layout.root_sectors);
finished:
    if (!found) return -2;
    *slot = fallback; copy_entry(entry, saved); return 0;
}
