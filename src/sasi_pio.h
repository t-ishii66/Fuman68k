/* SPDX-License-Identifier: MIT */
#ifndef FUMAN_SASI_PIO_H
#define FUMAN_SASI_PIO_H
#include <stdint.h>
/* Original polling transport based on the published SASI register/phase
 * interface. This is a read-only transport, not a CONFIG.SYS device driver.
 * Callbacks must perform exactly one volatile byte access and must not block.
 * No allocation, bus reset, interrupt configuration or write command occurs.
 * Caller serializes access to the bus and supplies actual device geometry. */
#define SASI_PIO_DATA   0xe96001UL
#define SASI_PIO_STATUS 0xe96003UL
#define SASI_PIO_SELECT 0xe96007UL
#define SASI_PIO_OK 0
#define SASI_PIO_INVALID (-1)
#define SASI_PIO_TIMEOUT (-2)
#define SASI_PIO_PHASE (-3)
#define SASI_PIO_STATUS_ERROR (-4)
#define SASI_PIO_MESSAGE_ERROR (-5)
struct sasi_pio_io {
    void *opaque;
    unsigned char (*read8)(void *opaque, unsigned long address);
    void (*write8)(void *opaque, unsigned long address, unsigned char value);
    /* Maximum status reads per wait. Nonzero; each command has finitely many
     * waits. This is a work bound rather than a calibrated time duration. */
    unsigned long poll_limit;
};
struct sasi_pio {
    struct sasi_pio_io io;
    unsigned target;             /* 0..7; selection mask = 1 << target */
    unsigned lun;                /* only LUN 0 supported initially */
    unsigned sector_bytes;       /* 256, 512 or 1024, explicitly configured */
    uint32_t capacity_sectors;
};
/* READ(6), split into commands of at most 256 sectors. Whole range checked
 * before touching the bus. count zero succeeds without I/O (out may be null).
 * done is required and reports whole sectors transferred into out, including
 * data received before a later status/message/transport failure. A nonzero
 * result therefore invalidates the request even when done equals count.
 * Output must hold count*sector_bytes bytes; no overlapping callback state.
 * On failure selection is released, but an outstanding device command may
 * remain busy. Recovery/reset belongs to an explicit higher-level policy. */
int sasi_pio_read(struct sasi_pio *ctx, uint32_t lba,
                  uint32_t count, unsigned char *out,
                  uint32_t *done);
#endif
