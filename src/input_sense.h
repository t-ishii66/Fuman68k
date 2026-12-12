/* Observed standard AUX input readiness; never consume a receive byte. */
#ifndef FUMAN_INPUT_SENSE_H
#define FUMAN_INPUT_SENSE_H
#include "file_core.h"
static int file_aux_input_status(struct file_handle *handles, unsigned handle,
    int (*sense)(void))
{
    struct file_handle *f = file_lookup(handles, handle);
    if (!f) return -1;
    /* Public replacement tests: CON, files and NUL report $FF without
       checking access mode or consuming input. */
    if (f->first != FILE_DEVICE) return 255;
    if (f->stamp == FILE_DEVICE_CON || f->stamp == FILE_DEVICE_NUL) return 255;
    if (f->stamp != FILE_DEVICE_AUX) return -1;
    (void)sense();
    /* Human public CINSNS returns $FF even when the public IOCS result is
       zero on the disconnected receiver. Do not infer the return from D0. */
    return 255;
}
#endif
