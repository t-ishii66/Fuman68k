/* Independent, bounded reader for the currently supported 2HD layout. */
#ifndef FUMAN_FAT12_H
#define FUMAN_FAT12_H

struct fat12_layout {
    unsigned long fat_lba, root_lba, root_sectors, data_lba, cluster_limit;
    unsigned short fat_sectors, root_entries;
};

static unsigned short fat_le16(const unsigned char *p)
{
    return (unsigned short)((unsigned short)p[1] << 8) | p[0];
}

static int fat12_layout_read(const unsigned char *boot, struct fat12_layout *out)
{
    unsigned long total = fat_le16(boot + 19);
    unsigned long reserved = fat_le16(boot + 14);
    unsigned long fats = fat_le16(boot + 22);
    unsigned long entries = fat_le16(boot + 17);
    unsigned long root, data, limit;
    if (fat_le16(boot + 11) != 1024 || boot[13] != 1 || boot[16] != 2 ||
        !fats || fats > 2 || !entries || entries > 192 ||
        total > 77UL * 2 * 8 || reserved < 1 || reserved >= total ||
        fat_le16(boot + 24) != 8 || fat_le16(boot + 26) != 2) return 0;
    root = reserved + 2 * fats;
    data = root + (entries * 32 + 1023) / 1024;
    if (data >= total) return 0;
    limit = total - data + 1;
    /* Both bytes of the last packed FAT entry must be available. */
    if (limit + limit / 2 + 1 >= fats * 1024) return 0;
    out->fat_lba = reserved;
    out->root_lba = root;
    out->root_sectors = data - root;
    out->data_lba = data;
    out->cluster_limit = limit;
    out->fat_sectors = (unsigned short)fats;
    out->root_entries = (unsigned short)entries;
    return 1;
}

static unsigned short fat12_next(const unsigned char *fat, unsigned short cluster)
{
    unsigned long off = cluster + cluster / 2;
    unsigned short pair = fat_le16(fat + off);
    return cluster & 1 ? pair >> 4 : pair & 0x0fff;
}

enum fat12_chain_result {
    FAT12_CHAIN_OK, FAT12_CHAIN_RANGE, FAT12_CHAIN_CYCLE,
    FAT12_CHAIN_SHORT, FAT12_CHAIN_LONG
};

/* Validate the whole chain before any file data is read into program RAM.
 * Layout validation is a prerequisite; each cluster holds exactly 1024 bytes.
 */
static enum fat12_chain_result fat12_chain_check(const unsigned char *fat,
    unsigned long limit, unsigned short first, unsigned long sectors)
{
    unsigned char seen[160];
    unsigned long i;
    unsigned short cluster = first;
    if (limit >= sizeof(seen) * 8 || limit < 2 || !sectors ||
        sectors > limit - 1) return FAT12_CHAIN_RANGE;
    for (i = 0; i < sizeof(seen); ++i) seen[i] = 0;
    for (i = 0; i < sectors; ++i) {
        unsigned char mask;
        if (cluster >= 0xff8) return FAT12_CHAIN_SHORT;
        if (cluster < 2 || cluster > limit) return FAT12_CHAIN_RANGE;
        mask = (unsigned char)(1U << (cluster & 7));
        if (seen[cluster >> 3] & mask) return FAT12_CHAIN_CYCLE;
        seen[cluster >> 3] |= mask;
        cluster = fat12_next(fat, cluster);
    }
    if (cluster >= 0xff8) return FAT12_CHAIN_OK;
    if (cluster < 2 || cluster > limit) return FAT12_CHAIN_RANGE;
    if (seen[cluster >> 3] & (1U << (cluster & 7))) return FAT12_CHAIN_CYCLE;
    return FAT12_CHAIN_LONG;
}
#endif
