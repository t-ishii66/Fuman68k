/* Original metadata reset, derived from public DRVCTRL9/10 probes. */
#ifndef FUMAN_DRIVE_CONTROL_RESET_H
#define FUMAN_DRIVE_CONTROL_RESET_H
#include "fat_write.h"
#include "dpb.h"
struct drive_control_volume {
    unsigned unit;
    char *current, *physical;
    struct fat_writer *writer;
    unsigned char *dpb;
    unsigned long driver, next;
};
static int drive_control_reset(struct drive_control_volume *v, unsigned mode,
    int busy, int (*status)(unsigned, unsigned))
{
    if (mode != 9 && mode != 10) return -1;
    if (v->unit >= 4) return -15;
    if (mode == 9) {
        if (busy) return -34;
        if (dpb_encode(v->dpb, v->unit, "", 0, v->driver, v->next)) return -13;
        v->current[0] = v->physical[0] = 0;
    }
    /* Unmounted or failed writers retain their state; this never mounts,
       flushes, or clears an I/O failure. A later fresh mount starts at 2. */
    if (v->writer) fat_writer_restore_hint(v->writer, 2);
    /* Public resets return presence, excluding not-ready/protect flags.
       IOCS function9 is read-only and never consumes function8 history. */
    return status(v->unit, 9);
}
#endif
