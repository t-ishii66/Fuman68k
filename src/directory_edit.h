/* Original directory mutation primitives; normalized ASCII 8.3 paths only.
 * Lookup never allocates. Explicit extension initializes before FAT linking.
 * Entry pointers are scratch-backed and valid only until the next disk read.
 */
#ifndef FUMAN_DIRECTORY_EDIT_H
#define FUMAN_DIRECTORY_EDIT_H
#include "write_session.h"
struct directory_slot {
    unsigned long lba;
    unsigned offset;
    int exists;
    unsigned long successor; /* absolute entry index; zero if directory ends */
};
/* 0: found entry or reusable slot; -2: invalid leaf; -3: missing parent;
 * -13: invalid volume/chain/I/O; -23: no slot in existing directory storage.
 * These are internal policies, not newly claimed Human68k error mappings.
 */
int directory_edit_locate(const struct file_volume *v, const char *path,
    struct directory_slot *slot, unsigned char entry[32]);
/* Free-slot-only leaf lookup for explicit duplicate-name CREATE. */
int directory_edit_locate_new(const struct file_volume *v, const char *path,
    struct directory_slot *slot, unsigned char entry[32]);
/* OPEN rotates from its last physical match, wrapping once. Cursor zero
 * starts at the beginning; other directory storage starts at its first match. */
int directory_edit_locate_open(const struct file_volume *v, const char *path,
    unsigned short cursor, struct directory_slot *slot, unsigned char entry[32]);
/* Normalized path's parent first cluster; zero is the fixed root. */
int directory_edit_parent(const struct file_volume *v, const char *path,
    unsigned short *first);
/* Recheck a full parent, initialize a free sector, then extend its chain.
 * Root stays fixed. On success return an available slot and its old bytes.
 * Failures can leave an empty extension, but never link stale directory data. */
int directory_edit_extend(struct write_session *s, struct file_volume *v,
    const char *path, struct directory_slot *slot, unsigned char entry[32]);
int directory_edit_extend_new(struct write_session *s, struct file_volume *v,
    const char *path, struct directory_slot *slot, unsigned char entry[32]);
/* Publish over an end marker only after preserving a successor end marker.
 * Caller keeps expected/replacement in independent buffers, not v->scratch.
 * Re-read and compare old entry; root cache follows successful physical writes.
 * A cross-sector successor is written first; no rollback on failure.
 */
int directory_edit_commit(struct write_session *s, struct file_volume *v,
    const struct directory_slot *slot, const unsigned char expected[32],
    const unsigned char replacement[32]);
#endif
