/* Independent public CONCTRL screen-mode mapping, MC68000/IPL IOCS. */
#ifndef FUMAN_CONSOLE_SCREEN_H
#define FUMAN_CONSOLE_SCREEN_H
static int console_control_screen(unsigned requested, unsigned *current,
    unsigned function_mode,
    int (*invoke)(unsigned, unsigned, unsigned, const char *))
{
    static const unsigned char crt[] = {16,16,4,4,8,12};
    unsigned previous = *current;
    requested &= 65535U;
    if (requested > 5) return (int)previous;
    invoke(0x10, crt[requested], 0, 0);
    if (requested == 1 || requested >= 3) invoke(0x90, 0, 0, 0);
    invoke(0x2e, 0, ((requested < 2 ? 95U : 63U) << 16) |
        (function_mode == 3 ? 31U : 30U), 0);
    *current = requested;
    return (int)previous;
}
#endif
