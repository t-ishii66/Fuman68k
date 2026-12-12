/* Public DRVCTRL controls; filesystem ownership remains with the caller. */
#ifndef FUMAN_DRIVE_CONTROL_ACTION_H
#define FUMAN_DRIVE_CONTROL_ACTION_H
static int drive_control_action(unsigned unit, unsigned mode, int busy,
    int (*flush)(unsigned), int (*control)(unsigned, unsigned))
{
    int result;
    if (mode < 1 || mode > 4) return -1;
    if (unit >= 4) return -15;
    if (mode == 1 && busy) return -34;
    if (mode == 3) {
        result = flush(unit);
        if (result) return result;
    }
    /* IOCS implements prohibition and blink state, including silent refusal
       to eject a prohibited drive. No descriptor or cwd is closed/reset. */
    return control(unit, mode);
}
#endif
