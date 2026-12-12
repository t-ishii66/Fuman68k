#ifndef FUMAN_BLOCK_H
#define FUMAN_BLOCK_H
#include "block_write_status.h"
int disk_read_sectors(unsigned long lba, unsigned long count, unsigned char *destination);
int disk_read_prefetch_supported(void);
/* Whole request validated first; partial writes are possible on I/O failure.
 * Returns 0 only when every sector completed, otherwise DISK_WRITE_*.
 * No FAT/cache updates or rollback are performed by this internal interface. */
int disk_write_sectors(unsigned long lba, unsigned long count, const unsigned char *source);
/* Explicit unit 0..3, same 2HD geometry/status contract. These never select
 * another filesystem volume implicitly and never change the boot handoff. */
int disk_read_unit(unsigned unit, unsigned long lba, unsigned long count, unsigned char *destination);
int disk_write_unit(unsigned unit, unsigned long lba, unsigned long count, const unsigned char *source);
/* Read-only IOCS status/history queries: mode 0, 8 or 9; byte result. */
int disk_drive_status(unsigned unit, unsigned mode);
/* State-changing IOCS floppy controls, modes 1..4; byte result. */
int disk_drive_control(unsigned unit, unsigned mode);
#endif
