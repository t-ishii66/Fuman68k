/* Original read-only extent enumeration over our validated FAT12 snapshot. */
#ifndef FUMAN_FILE_FATCHK_H
#define FUMAN_FILE_FATCHK_H
#include "file_core.h"

static int fatchk_emit(unsigned char *out, unsigned *used, unsigned limit,
                       unsigned width, unsigned long value)
{
    unsigned i;
    if (width == 2 && value > 65535UL) value = 65535UL;
    for (i = 0; i < width; ++i)
        out[*used + i] = (unsigned char)(value >> (8 * (width - i - 1)));
    *used += width;
    /* Public long-mode short-LEN observations check after each whole field.
       At a field boundary the next field can exceed LEN by up to four bytes. */
    return *used > limit ? -14 : 0;
}

static int file_fatchk_chain(const struct file_volume *volume,
    unsigned short first, unsigned char *out, unsigned limit, unsigned wide)
{
    struct directory_reader reader;
    unsigned short cluster = first;
    unsigned used = 2, width = wide ? 4 : 2;
    reader.layout = &volume->layout; reader.root = volume->root;
    reader.fat = volume->fat; reader.scratch = volume->scratch;
    reader.read = volume->read;
    if (!volume->mounted || (first && !directory_chain_valid(&reader, first)))
        return -13;
    while (cluster) {
        unsigned short next;
        unsigned long sector = volume->layout.data_lba + cluster - 2, count = 1;
        for (;;) {
            next = fat12_next(volume->fat, cluster);
            if (next >= 0xff8 || next != cluster + 1) break;
            cluster = next;
            ++count;
        }
        if (fatchk_emit(out, &used, limit, width, sector) ||
            fatchk_emit(out, &used, limit, width, count)) return -14;
        if (next >= 0xff8) break;
        cluster = next;
    }
    if (fatchk_emit(out, &used, limit, width, 0)) return -14;
    return (int)used;
}
#endif
