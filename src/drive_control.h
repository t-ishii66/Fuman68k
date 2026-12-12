/* Original read-only DOS DRVCTRL adapter. Never consumes IOCS history. */
#ifndef FUMAN_DRIVE_CONTROL_H
#define FUMAN_DRIVE_CONTROL_H
#include "drive_state.h"
static int drive_control_status(const struct drive_state *state, unsigned argument,
    int (*status)(unsigned, unsigned))
{
    unsigned drive;
    if (argument & 0xff00U) return -1; /* Other modes remain unsupported. */
    drive = drive_request_number(state, argument & 255U);
    if (!drive || drive > 4U) return -15;
    return status(drive - 1U, 0);
}
#endif
