/* Own per-volume workspace. Reserved once after RAM detection, not per EXEC. */
#ifndef FUMAN_SECONDARY_WRITER_H
#define FUMAN_SECONDARY_WRITER_H
#include "layout.h"
#include "direct_clean_cache.h"
#include "write_session.h"
#include "sector_writeback.h"
#include "pending_fat.h"
#define SECONDARY_WRITER_SLOTS 2U
#define SECONDARY_WRITER_RESERVATIONS 4U
#define SECONDARY_CLEAN_SLOTS 64U
struct secondary_writer_workspace {
    struct write_session session;
    struct sector_writeback cache;
    struct pending_fat pending;
    struct pending_fat_item allocations[SECONDARY_WRITER_RESERVATIONS];
    unsigned char mirror[2048], work[2048];
    struct sector_writeback_slot slots[SECONDARY_WRITER_SLOTS];
    /* Clean read pages are independent of the two pending dirty slots. */
    struct sector_writeback clean;
    struct sector_writeback_slot clean_slots[SECONDARY_CLEAN_SLOTS];
    unsigned char read_ahead[8192] __attribute__((aligned(4)));
    struct direct_clean_cache large_boot,large_secondary;
};
typedef char secondary_read_ahead_align4[
    (__builtin_offsetof(struct secondary_writer_workspace,read_ahead)&3)?-1:1];
typedef char secondary_slots_align4[
    (__builtin_offsetof(struct secondary_writer_workspace,slots)&3)?-1:1];
typedef char secondary_clean_slots_align4[
    (__builtin_offsetof(struct secondary_writer_workspace,clean_slots)&3)?-1:1];
typedef char direct_clean_reservation_must_fit[
    2*DIRECT_CLEAN_BYTES<=FUMAN_DIRECT_CACHE_BYTES ? 1 : -1];
typedef char secondary_writer_must_fit[
    sizeof(struct secondary_writer_workspace)<=SECONDARY_WRITER_BYTES ? 1 : -1];
extern struct secondary_writer_workspace *secondary_writer_workspace;
int secondary_write_prepare(void);
int secondary_write_flush(void);
int secondary_write_failed(void);
void secondary_write_invalidate(void);
void secondary_write_reset(void);
#endif
