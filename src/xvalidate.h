/* Original, bounded .X validation. Shared by target and host tests. */
#ifndef FUMAN_XVALIDATE_H
#define FUMAN_XVALIDATE_H

static int x_sections_valid(unsigned long file_size, unsigned long entry,
                            unsigned long text, unsigned long data,
                            unsigned long bss, unsigned long reloc,
                            unsigned long symbols, unsigned long memory_limit)
{
    unsigned long remaining;
    if (file_size < 64) return 0;
    remaining = file_size - 64;
    if (text > remaining) return 0;
    remaining -= text;
    if (data > remaining) return 0;
    remaining -= data;
    if (reloc > remaining) return 0;
    remaining -= reloc;
    /* Public EXEC permits undeclared trailing bytes; declared sections must fit. */
    if (symbols > remaining) return 0;
    /* text + data is now bounded by file_size - 64. */
    if (text > memory_limit || data > memory_limit - text) return 0;
    if (bss > memory_limit - text - data) return 0;
    return !(entry & 1) && entry < text + data;
}

static int x_fixup_valid(unsigned long fix, unsigned long delta,
                         unsigned long image_size)
{
    if (image_size < 4 || fix > image_size - 4) return 0;
    if (delta > image_size - 4 - fix) return 0;
    return !((fix + delta) & 1);
}
#endif
