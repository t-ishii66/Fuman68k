/* Public CONCTRL scroll region, measured with the default function-key mode. */
#ifndef FUMAN_CONSOLE_REGION_H
#define FUMAN_CONSOLE_REGION_H
static int console_control_region(unsigned first, unsigned second, unsigned limit,
    unsigned (*size_query)(void),
    int (*invoke)(unsigned, unsigned, unsigned, const char *))
{
    unsigned size;
    first &= 65535U;
    second &= 65535U;
    if (((first + second) & 65535U) > limit) return -1;
    size = size_query();
    return invoke(0x2e, (first << 4) & 65535U,
        (size & 0xffff0000U) | ((second - 1U) & 65535U), 0);
}
#endif
