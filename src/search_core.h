/* Original bounded FAT12 directory search. Caller-owned first 21 bytes are opaque state. */
#ifndef FUMAN_SEARCH_CORE_H
#define FUMAN_SEARCH_CORE_H
#include "path_core.h"
#include "human_pattern.h"
#define FILE_SEARCH_BYTES 53
static file_u32 search_be32(const unsigned char *p)
{
    return ((file_u32)p[0] << 24) | ((file_u32)p[1] << 16) | ((file_u32)p[2] << 8) | p[3];
}
static void search_put32(unsigned char *p, file_u32 value)
{
    p[0] = value >> 24; p[1] = value >> 16; p[2] = value >> 8; p[3] = value;
}
static int file_search_next(const struct file_volume *v, unsigned char *result, file_u32 generation)
{
    unsigned i, j, limit, initial = 1;
    unsigned short first, cluster;
    struct directory_reader reader;
    if (!v->mounted) return -13;
    if (result[0] != 'S' || search_be32(result + 1) != generation) return -18;
    i = ((unsigned)result[5] << 8) | result[6];
    first = ((unsigned)result[19] << 8) | result[20];
    cluster = first;
    limit = first ? (v->layout.cluster_limit - 1) * 32 : v->layout.root_entries;
    if (i > limit) return -18;
    if ((result[7]&0xc0)==0x40 && i) return -18;
    if (first) {
        reader.layout = &v->layout; reader.root = v->root; reader.fat = v->fat;
        reader.scratch = v->scratch; reader.read = v->read;
        if (!directory_chain_valid(&reader, first)) return -13;
        for (j = 0; j < i / 32; ++j) {
            cluster = fat12_next(v->fat, cluster);
            if (cluster >= 0xff8) goto exhausted;
        }
    }
    for (; i < limit; ++i) {
        const unsigned char *e;
        if (first) {
            if (initial || !(i & 31)) {
                if (!initial) cluster = fat12_next(v->fat, cluster);
                if (cluster >= 0xff8) break;
                if (v->read(v->layout.data_lba + cluster - 2, 1, v->scratch) < 0) return -13;
                initial = 0;
            }
            e = v->scratch + (i & 31) * 32;
        } else e = v->root + i * 32;
        if (!e[0]) break;
        if (e[0] == 0xe5 || (e[11] & 8) || (e[11] & 6 & ~result[7])) continue;
        if (e[11] & 0x10) {
            if (!(result[7] & 0x10)) continue;
        } else if (!(e[11] & result[7] & 0x21)) continue;
        if (!human_pattern_matches(e,result+8)) continue;
        result[5] = (i+1) >> 8; result[6] = i+1;
        result[21] = e[11];
        result[22] = e[23]; result[23] = e[22];
        result[24] = e[25]; result[25] = e[24];
        result[26] = e[31]; result[27] = e[30]; result[28] = e[29]; result[29] = e[28];
        {
            unsigned char name[HUMAN_NAME_BYTES];
            human_name_load(e,name);
            human_name_text(name,(char *)result+30);
        }
        return 0;
    }
exhausted:
    result[5] = result[6] = 0xff;
    return (result[7]&0x40) ? -2 : (first ? -2 : -18);
}
static int file_search_first_at(const struct file_volume *v, unsigned char *result,
    const char *pattern, unsigned attribute, file_u32 generation, unsigned short first)
{
    unsigned char name[11];
    unsigned i;
    int status;
    if (!v->mounted) return -13;
    if (attribute > 0x3f) return -12;
    if (!file_pattern83(pattern, name)) {
        /* Legacy internal wildcard helper keeps its no-match contract. Public
         * DOS path search validates the whole literal/pattern separately. */
        for (i = 0; i < PATH_INPUT_BYTES && pattern[i]; ++i)
            if (pattern[i] == '*' || pattern[i] == '?') return -2;
        return -13;
    }
    result[0] = 'S'; search_put32(result + 1, generation);
    result[5] = result[6] = 0; result[7] = attribute;
    for (i = 0; i < 11; ++i) result[8+i] = name[i];
    result[19] = first >> 8; result[20] = first;
    status = file_search_next(v, result, generation);
    return status == -18 ? -2 : status;
}
static inline int file_search_first(const struct file_volume *v, unsigned char *result,
    const char *pattern, unsigned attribute, file_u32 generation)
{
    return file_search_first_at(v, result, pattern, attribute, generation, 0);
}
static int file_search_path(const struct file_volume *v, unsigned char *result,
    const char *pattern, const char *current, unsigned drive,
    unsigned attribute, file_u32 generation)
{
    char parent[PATH_INPUT_BYTES], resolved[PATH_INPUT_BYTES], normalized[PATH_INPUT_BYTES];
    unsigned char validated[11];
    const unsigned char *entry;
    unsigned i, split = 0;
    unsigned short first = 0;
    int status,wild;
    /* FILES callers may use Unix-style separators. Normalize only this API's
     * bounded input, preserving double-byte characters and caller storage. */
    for (i = 0; i < PATH_INPUT_BYTES && pattern[i]; ++i) {
        normalized[i]=pattern[i];
        if (human_name_lead((unsigned char)pattern[i]) && i+1 < PATH_INPUT_BYTES && pattern[i+1]) {
            ++i;normalized[i]=pattern[i];
        } else if (pattern[i]=='/') normalized[i]='\\';
    }
    if (i == PATH_INPUT_BYTES) return -3;
    normalized[i]=0;pattern=normalized;
    for (i=0;pattern[i];++i) {
        if(human_name_lead((unsigned char)pattern[i]) && pattern[i+1]) ++i;
        else if(pattern[i]=='\\' || (i==1 && pattern[i]==':')) split=i+1;
    }
    for (i = 0; i < split; ++i) parent[i] = pattern[i];
    parent[split] = 0;
    status = path_resolve(v, current, parent, drive, resolved, 3);
    if (status) return status;
    if (*resolved) {
        status = file_find_mode(v, resolved, &entry, 1);
        if (status) return status;
        first = fat_le16(entry + 26); /* Read before scratch is reused. */
    }
    /* A final literal dot names the on-disk directory entry, rather than
     * separating an empty basename from an extension. Keep wildcard grammar
     * unchanged; unlike parent components, this leaf is searched in place. */
    if (first && pattern[split]=='.' && (!pattern[split+1] ||
        (pattern[split+1]=='.' && !pattern[split+2]))) {
        for(i=0;i<11;++i) validated[i]=' ';
        validated[0]='.';
        if(pattern[split+1]) validated[1]='.';
        wild=0;
    } else wild=human_pattern_compile(pattern+split,validated);
    if(wild<0) return wild;
    result[0]='S';search_put32(result+1,generation);
    result[5]=result[6]=0;
    result[7]=(unsigned char)((attribute&0x3fU)|0x40U|(wild?0x80U:0));
    for(i=0;i<11;++i) result[8+i]=validated[i];
    result[19]=first>>8;result[20]=first;
    status=file_search_next(v,result,generation);
    return status==-18 ? -2 : status;
}
#endif
