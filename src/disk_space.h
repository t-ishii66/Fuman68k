/* Original DOS DSKFRE for the supported single mounted 2HD FAT12 volume. */
#ifndef FUMAN_DISK_SPACE_H
#define FUMAN_DISK_SPACE_H
#include "file_core.h"
static int file_disk_space(const struct file_volume *v, unsigned drive,
    unsigned current_drive, unsigned char *buffer)
{
    unsigned c, free = 0, values[4], i;
    if (drive > 26 || (drive && drive - 1 != current_drive)) return -15;
    if (!v->mounted) return -13;
    for (c = 2; c <= v->layout.cluster_limit; ++c)
        if (!fat12_next(v->fat, (unsigned short)c)) ++free;
    values[0] = free; values[1] = (unsigned)v->layout.cluster_limit - 1;
    values[2] = 1; values[3] = 1024;
    for (i = 0; i < 4; ++i) {
        buffer[i * 2] = (unsigned char)(values[i] >> 8);
        buffer[i * 2 + 1] = (unsigned char)values[i];
    }
    return (int)(free * 1024U);
}
#endif
