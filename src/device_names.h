/* Original bounded DOS device-name recognition from public OPEN observations. */
#ifndef FUMAN_DEVICE_NAMES_H
#define FUMAN_DEVICE_NAMES_H
#include "file_core.h"
static int device_ascii(unsigned char c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}
/* Return 1 for a registered device, 0 for an ordinary path, or a name error.
   Devices are resolved before disk directories: even a missing parent is valid. */
static int file_device_name(const char *input, unsigned *kind, unsigned *info)
{
    const char *p = input, *leaf, *end, *base;
    unsigned n, k, value;
    int bad_drive = 0, colon = 0;
    for (n = 0; n < 256 && input[n]; ++n) {}
    if (n == 256) return -3;
    if (p[0] && p[1] == ':') {
        int c = device_ascii((unsigned char)p[0]);
        bad_drive = c < 'A' || c > 'Z'; p += 2;
    }
    leaf = p;
    while (*p) {
        if (human_name_lead((unsigned char)*p) && p[1]) { p += 2; continue; }
        if (*p == '\\') leaf = p + 1;
        if (*p == ':') colon = 1;
        ++p;
    }
    end = p;
    while (leaf < end && *leaf == ' ') ++leaf;
    while (end > leaf && end[-1] == ' ') --end;
    base = leaf;
    while (base < end && *base != '.' && *base != ':') ++base;
    while (base > leaf && base[-1] == ' ') --base;
    if (base - leaf != 3) return 0;
    if (device_ascii(leaf[0]) == 'N' && device_ascii(leaf[1]) == 'U' &&
        device_ascii(leaf[2]) == 'L') { k = FILE_DEVICE_NUL; value = 0x80e4; }
    else if (device_ascii(leaf[0]) == 'C' && device_ascii(leaf[1]) == 'O' &&
             device_ascii(leaf[2]) == 'N') { k = FILE_DEVICE_CON; value = 0x80c3; }
    else if (device_ascii(leaf[0]) == 'A' && device_ascii(leaf[1]) == 'U' &&
             device_ascii(leaf[2]) == 'X') { k = FILE_DEVICE_AUX; value = 0x80c0; }
    else if (device_ascii(leaf[0]) == 'P' && device_ascii(leaf[1]) == 'R' &&
             device_ascii(leaf[2]) == 'N') { k = FILE_DEVICE_PRN; value = 0x80c0; }
    else return 0;
    if (bad_drive) return -15;
    if (colon) return -13;
    *kind = k; *info = value;
    return 1;
}
#endif
