/* Own physical-volume epochs. B_DRVCHK8 is consumed by this OS, not apps. */
#ifndef FUMAN_DISK_MEDIA_H
#define FUMAN_DISK_MEDIA_H
#define DISK_MEDIA_UNITS 4U
struct disk_media_unit {
    unsigned known,lost,epoch,search_run,search_epoch,search_token;
};
struct disk_media_state {
    struct disk_media_unit unit[DISK_MEDIA_UNITS];
    unsigned serial,boot;
};
extern struct disk_media_state disk_media_state;
void disk_media_initialize(unsigned boot);
int disk_media_claim(unsigned unit);
/* A driver may establish a new physical baseline while old DOS handles
 * remain: retain an invalid FS snapshot until their owner releases them. */
int disk_media_claim_raw(unsigned unit);
int disk_media_check(unsigned unit);
/* Only filesystem cache reads may use this operation-local optimization.
 * Ordinary checks and every physical I/O remain forced. Tokens support nesting. */
struct disk_media_read_scope { unsigned active,unit,epoch,failure; };
void disk_media_read_enter(unsigned unit,struct disk_media_read_scope *saved);
void disk_media_read_leave(const struct disk_media_read_scope *saved);
void disk_media_read_failed(unsigned unit);
int disk_media_read_check(unsigned unit);
int disk_media_boot_check(void);
unsigned disk_media_known(unsigned unit);
unsigned disk_media_lost(unsigned unit);
unsigned disk_media_epoch(unsigned unit);
/* Successful controlled removal invalidates the old mount immediately,
 * without consuming IOCS history needed to claim the replacement. */
void disk_media_removed(unsigned unit);
unsigned disk_media_search_token(unsigned unit,unsigned run);
/* Filesystem snapshot loss is distinct from a physical exchange. */
unsigned disk_media_fs_flags(unsigned unit);
void disk_media_fs_invalidate(unsigned unit,unsigned uncertain);
int disk_media_fs_accept(unsigned unit);
#endif
