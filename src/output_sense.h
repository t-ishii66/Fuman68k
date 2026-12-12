/* Readiness is distinct from data access permission. Public device status only. */
#ifndef FUMAN_OUTPUT_SENSE_H
#define FUMAN_OUTPUT_SENSE_H
#include "file_core.h"
static int file_output_sense(struct file_handle *handles, unsigned handle,
    int (*aux)(void), int (*prn)(void))
{
    struct file_handle *f = file_lookup(handles, handle);
    if (!f) return 0; /* Unmeasured invalid/closed descriptor guard. */
    if (f->first != FILE_DEVICE) return 255;
    if (f->stamp == FILE_DEVICE_AUX) return aux() ? 255 : 0;
    if (f->stamp == FILE_DEVICE_PRN) return prn() ? 255 : 0;
    if (f->stamp == FILE_DEVICE_CON || f->stamp == FILE_DEVICE_NUL) return 255;
    return 0; /* No readiness policy for unsupported drivers. */
}
#endif
