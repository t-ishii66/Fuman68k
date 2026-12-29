/* SPDX-License-Identifier: MIT */
#ifndef FUMAN_SCSI_SPC_PIO_H
#define FUMAN_SCSI_SPC_PIO_H
#include <stdint.h>
/* Original read-only MB89352 initiator, using TEMP manual handshake only.
 * Caller serializes the bus. Callbacks are bounded volatile byte accesses;
 * caller supplies bus-error protection and an accessible byte-addressed base.
 * X68000 internal base E96020, external CZ-6BS1 base EA0000.
 * No bus/chip RESET, DREG, DMA, interrupt enable or media write is issued.
 * No disconnect/reselection, linked commands or nonzero LUN supported.
 * A failed command may leave the target busy; recovery is caller policy.
 */
#define SCSI_SPC_OK 0
#define SCSI_SPC_INVALID (-1)
#define SCSI_SPC_TIMEOUT (-2)
#define SCSI_SPC_PHASE (-3)
#define SCSI_SPC_STATUS (-4)
#define SCSI_SPC_MESSAGE (-5)
#define SCSI_SPC_BUSY (-6)
struct scsi_spc_io {
 void *opaque;
 unsigned char (*read8)(void *,unsigned long);
 void (*write8)(void *,unsigned long,unsigned char);
 unsigned long poll_limit;
};
struct scsi_spc_pio {
 struct scsi_spc_io io;
 unsigned long base;
 unsigned initiator,target; /* distinct 0..7 */
 unsigned sector_bytes; /* capacity query fills this; 256/512/1024 accepted */
 uint32_t capacity_sectors;
};
/* READ CAPACITY(10), rejects unrepresentable last-LBA FFFFFFFF and unsupported
 * block sizes. Outputs updated only after complete successful transaction. */
int scsi_spc_capacity(struct scsi_spc_pio *);
/* READ(10), range validated before I/O; split at 65535 sectors per command.
 * done counts whole received sectors even on later status/transport failure.
 * A nonzero return invalidates the request even if done equals count.
 * out holds count*sector_bytes bytes, nonoverlapping transport/callback state.
 * Zero count succeeds without I/O and permits null out; done is mandatory. */
int scsi_spc_read(struct scsi_spc_pio *,uint32_t lba,uint32_t count,
                  unsigned char *out,uint32_t *done);
#endif
