/* Original bounded FAT12 directory reader. A validated mounted layout is required.
 * first == 0 selects the fixed root; other values select a directory chain.
 * Returned entries point into root or scratch and are invalidated by later reads.
 */
#ifndef FUMAN_DIRECTORY_CORE_H
#define FUMAN_DIRECTORY_CORE_H
#include "fat12.h"
#include "name83.h"
#include "human_pattern.h"
struct directory_reader {
    const struct fat12_layout *layout;
    const unsigned char *root, *fat;
    unsigned char *scratch;
    int (*read)(unsigned long, unsigned long, unsigned char *);
};
static int directory_chain_valid(const struct directory_reader *r, unsigned short first)
{
    unsigned long remaining = r->layout->cluster_limit;
    unsigned short cluster = first;
    if (remaining < 2 || remaining > 77UL * 2 * 8 + 1) return 0;
    /* There are at most limit-1 data clusters. Any longer walk must cycle.
       Preflight the entire chain before accepting even a first-sector match. */
    while (--remaining) {
        if (cluster < 2 || cluster > r->layout->cluster_limit) return 0;
        cluster = fat12_next(r->fat, cluster);
        if (cluster >= 0xff8) return 1;
    }
    return 0;
}
static int directory_scan_mode(const unsigned char *data, unsigned count,
    const unsigned char name[11], unsigned skip_attributes, const unsigned char **entry, unsigned pattern)
{
    unsigned i;
    for (i = 0; i < count; ++i) {
        const unsigned char *e = data + i * 32;
        if (!e[0]) return -1; /* End marker terminates the whole directory. */
        if (e[0] == 0xe5 || (e[11] & skip_attributes)) continue;
        if (pattern ? human_pattern_matches(e,name) : human_name_key_equal(e,name)) { *entry = e; return 1; }
    }
    return 0;
}
static int directory_find_mode(const struct directory_reader *r, unsigned short first,
    const unsigned char name[11], unsigned skip_attributes, const unsigned char **entry, unsigned pattern)
{
    unsigned short cluster = first;
    int status;
    if (!r->layout || !r->root || !r->fat || !r->scratch || !r->read) return -13;
    if (!first)
        return directory_scan_mode(r->root, r->layout->root_entries, name,
                              skip_attributes, entry, pattern) == 1 ? 0 : -2;
    if (!directory_chain_valid(r, first)) return -13;
    do {
        if (r->read(r->layout->data_lba + cluster - 2, 1, r->scratch) < 0) return -13;
        status = directory_scan_mode(r->scratch, 1024 / 32, name, skip_attributes, entry, pattern);
        if (status == 1) return 0;
        if (status < 0) return -2;
        cluster = fat12_next(r->fat, cluster);
    } while (cluster < 0xff8);
    return -2;
}
static inline int directory_scan(const unsigned char *data, unsigned count,
    const unsigned char name[11], unsigned skip_attributes, const unsigned char **entry)
{ return directory_scan_mode(data,count,name,skip_attributes,entry,0); }
static inline int directory_find(const struct directory_reader *r, unsigned short first,
    const unsigned char name[11], unsigned skip_attributes, const unsigned char **entry)
{ return directory_find_mode(r,first,name,skip_attributes,entry,0); }
#endif
