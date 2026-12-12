#include "fat_journal.h"
static unsigned short checksum(const unsigned char *p)
{
    unsigned short value = 0xffff;
    unsigned i, bit;
    for (i = 0; i < 16; ++i) {
        value ^= (unsigned short)((unsigned)p[i] << 8);
        for (bit = 0; bit < 8; ++bit)
            value = (unsigned short)((value << 1) ^ ((value & 0x8000) ? 0x1021 : 0));
    }
    return value;
}
static unsigned short word(const unsigned char *p)
{
    return (unsigned short)(p[0] | ((unsigned)p[1] << 8));
}
int fat_journal_set(unsigned char *p, unsigned state, unsigned generation)
{
    static const char magic[] = "FUMANJ01";
    unsigned i;
    unsigned short crc;
    if (!p || state > 1) return -1;
    for (i = 0; i < 8; ++i) p[i] = (unsigned char)magic[i];
    p[8] = (unsigned char)state; p[9] = (unsigned char)~state;
    p[10] = 1; p[11] = 0;
    for (i = 0; i < 4; ++i) p[12 + i] = (unsigned char)(generation >> (8 * i));
    crc = checksum(p);
    p[16] = (unsigned char)crc; p[17] = (unsigned char)(crc >> 8);
    crc = (unsigned short)~crc;
    p[18] = (unsigned char)crc; p[19] = (unsigned char)(crc >> 8);
    return 0;
}
void fat_journal_format(unsigned char *p)
{
    unsigned i;
    for (i = 0; i < FAT_JOURNAL_BYTES; ++i) p[i] = 0;
    fat_journal_set(p, 0, 0);
}
int fat_journal_decode(const unsigned char *p, unsigned *generation)
{
    static const char magic[] = "FUMANJ01";
    unsigned i, value = 0;
    unsigned short crc;
    if (!p) return FAT_JOURNAL_INVALID;
    for (i = 0; i < 8; ++i) if (p[i] != (unsigned char)magic[i]) return FAT_JOURNAL_INVALID;
    if (p[8] > 1 || p[9] != (unsigned char)~p[8] || p[10] != 1 || p[11])
        return FAT_JOURNAL_INVALID;
    crc = checksum(p);
    if (word(p + 16) != crc || word(p + 18) != (unsigned short)~crc)
        return FAT_JOURNAL_INVALID;
    for (i = 0; i < 4; ++i) value |= (unsigned)p[12 + i] << (8 * i);
    if (generation) *generation = value;
    return p[8];
}
