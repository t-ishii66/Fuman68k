/* Original closed-file deletion; live-stream semantics are a separate profile. */
#ifndef FUMAN_FILE_DELETE_H
#define FUMAN_FILE_DELETE_H
#include "directory_edit.h"
int file_delete_closed(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned short *locations,
    const char *path);
/* Initial live profile: readonly streams with one physical data cluster.
 * Deletion immediately frees FAT; subsequent reads address the cached cluster.
 * Writable/multi-cluster streams remain preflight-rejected without disk mutation. */
int file_delete_readers(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned char *unlinked, const char *path);
/* Writable one-cluster, clean writable multi-cluster and readonly multi-cluster
 * streams may be unlinked.
 * Multi-cluster READ supports only the confirmed first-cluster window.
 * The caller handles delayed metadata publication with the sharing-error UI.
 * Allocation-changing stale writes remain separately guarded. */
int file_delete_live(struct write_session *s, struct file_volume *v,
    const struct file_handle *handles, const unsigned char *access,
    const unsigned short *locations, unsigned char *unlinked,
    const unsigned char *dirty, const char *path);
int file_unlinked_read(struct file_volume *v, struct file_handle *f,
    unsigned char *destination, unsigned count);
/* Prepare the observed boundary error without advancing the cursor. Partial
 * sector reads transfer their first-cluster prefix; an aligned whole-sector
 * request fails before transfer. Only a still-free first cluster is covered. */
int file_unlinked_boundary_prepare(struct file_volume *v, struct file_handle *f,
    unsigned char *destination, unsigned count);
int file_unlinked_rebound(struct write_session *s, struct file_volume *v,
    const struct file_handle *f, unsigned short location);
/* Confirm an unreallocated, still-matching single-cluster tombstone without
 * publishing metadata. No allocation, descriptor mutation, or disk write. */
int file_unlinked_free_check(struct write_session *s, struct file_volume *v,
    const struct file_handle *f, unsigned short location, const unsigned char name[11]);
#endif
