/* Public CONCTRL basic-mode forwarding. Guest text pointer is opaque here. */
#ifndef FUMAN_CONSOLE_CONTROL_H
#define FUMAN_CONSOLE_CONTROL_H
static int console_control_basic(unsigned mode, unsigned first, unsigned second,
    int (*invoke)(unsigned, unsigned, unsigned, const char *))
{
    if (mode == 17 || mode == 18)
        return invoke(mode == 17 ? 0xae : 0xaf, 0, 0, 0);
    if (mode > 13) return -1; /* Remaining modes are a separate comparison. */
    if (mode == 1)
        return invoke(0x21, 0, 0, (const char *)(unsigned long)first);
    if (mode == 4 || mode == 5) return invoke(0x20+mode, 0, 0, 0);
    return invoke(0x20+mode, first & 65535U,
        mode == 3 ? second & 65535U : 0, 0);
}
#endif
