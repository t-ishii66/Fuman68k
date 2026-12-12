/* Driver-backed FAT12 volumes. Physical geometry is never rewritten.
 * Generic file cores see an internal two-FAT layout through sector translation.
 * Initial contract: 1024 bytes/sector, one sector/cluster, bounded FAT12. */
#ifndef FUMAN_EXTERNAL_VOLUME_H
#define FUMAN_EXTERNAL_VOLUME_H
#include "file_writeback.h"
#define EXTERNAL_VOLUME_SLOTS 2U
#define EXTERNAL_VOLUME_RESERVATIONS 2U
struct external_volume_geometry {
    unsigned long total_sectors,fat_lba;
    unsigned short fat_sectors,root_entries;
    unsigned char fat_count,media;
};
struct external_volume_ops {
    int (*read)(void *,unsigned long,unsigned long,unsigned char *);
    int (*write)(void *,unsigned long,unsigned long,const unsigned char *);
    /* 0: same; 2: unknown, revalidate committed metadata; other: error.
     * Unknown permits an initial fresh mount. It never discards dirty data. */
    int (*check)(void *);
};
struct external_volume {
    struct file_volume volume;
    struct write_session session;
    struct sector_writeback cache;
    struct pending_fat pending;
    struct sector_writeback_slot slots[EXTERNAL_VOLUME_SLOTS];
    struct pending_fat_item reservations[EXTERNAL_VOLUME_RESERVATIONS];
    struct external_volume_geometry actual;
    struct external_volume_ops ops;
    void *context;
    unsigned long actual_root,actual_data,virtual_total;
    int attached;
    unsigned short cursor;
    char current[64],physical[64];
    unsigned char boot[1024],root[6144],fat[2048],mirror[2048],work[2048];
    unsigned char scratch[1024] __attribute__((aligned(4)));
};
/* Explicit lifetime reset; caller must close/flush before discarding a mount. */
void external_volume_initialize(struct external_volume *);
/* Caller's per-slot shims forward to read/write/cached_read below. No global
 * active-volume pointer is used, so open handles survive drive switches. */
int external_volume_mount(struct external_volume *,const struct external_volume_geometry *,
    const struct external_volume_ops *,void *,
    int (*read_shim)(unsigned long,unsigned long,unsigned char *),
    int (*write_shim)(unsigned long,unsigned long,const unsigned char *),
    int (*cached_read_shim)(unsigned long,unsigned long,unsigned char *));
int external_volume_check(struct external_volume *);
/* Low transport only: caller checks media at the enclosing operation boundary.
 * Never re-enter media checks during a multi-replica FAT transaction. UNKNOWN
 * revalidation identifies the committed FAT/root, not arbitrary data bytes;
 * geometry-changing removable-media auto-remount remains unsupported. */
int external_volume_read(struct external_volume *,unsigned long,unsigned long,unsigned char *);
int external_volume_write(struct external_volume *,unsigned long,unsigned long,const unsigned char *);
int external_volume_cached_read(struct external_volume *,unsigned long,unsigned long,unsigned char *);
int external_volume_prepare(struct external_volume *);
int external_volume_flush(struct external_volume *);
int external_volume_free(const struct external_volume *,unsigned long *,unsigned long *);
#endif
