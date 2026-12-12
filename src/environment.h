/* Independently authored bounded lookup of a caller-owned public environment. */
#ifndef FUMAN_ENVIRONMENT_H
#define FUMAN_ENVIRONMENT_H
#define ENVIRONMENT_LIMIT 4096U
/* Replacements are removed and appended. NULL/empty values delete, including
 * an absent name (success). Stage the complete entry before moving aliases. */
static inline int environment_set(const char *name, unsigned char *environment,
    const char *value)
{
    unsigned size, name_length, value_length=0, start, end, tail, match=0;
    unsigned removed=0, entry_length, i;
    unsigned char entry[512];
    if (!name || !environment) return -13;
    for (name_length=0; name_length<256 && name[name_length]; ++name_length) {}
    if (name_length==256) return -1;
    if (value) {
        for (value_length=0; value_length<256 && value[value_length]; ++value_length) {}
        if (value_length==256) return -1;
    }
    size=((unsigned)environment[0]<<24)|((unsigned)environment[1]<<16)|
        ((unsigned)environment[2]<<8)|environment[3];
    if (size<6 || size>ENVIRONMENT_LIMIT) return -13;
    for (start=4; start<size && environment[start]; start=end+1) {
        for (end=start; end<size && environment[end]; ++end) {}
        if (end==size) return -13;
        if (!match && end-start>name_length && environment[start+name_length]=='=') {
            for (i=0; i<name_length && environment[start+i]==(unsigned char)name[i]; ++i) {}
            if (i==name_length) { match=start; removed=end-start+1; }
        }
    }
    if (start==size) return -13;
    tail=start;
    entry_length=value_length ? name_length+value_length+2 : 0;
    if (entry_length && entry_length+1>size-(tail-removed)) return -1;
    if (entry_length) {
        for (i=0; i<name_length; ++i) entry[i]=(unsigned char)name[i];
        entry[name_length]='=';
        for (i=0; i<=value_length; ++i) entry[name_length+1+i]=(unsigned char)value[i];
    }
    if (match) for (i=match; i<=tail-removed; ++i) environment[i]=environment[i+removed];
    tail-=removed;
    for (i=0; i<entry_length; ++i) environment[tail+i]=entry[i];
    environment[tail+entry_length]=0;
    return 0;
}
static int environment_get(const char *name, const unsigned char *environment,
    unsigned char *output)
{
    unsigned size, name_length, start, end, separator, i, length;
    unsigned char value[256];
    if (!name || !environment || !output) return -13;
    for (name_length = 0; name_length < 256 && name[name_length]; ++name_length) {}
    if (name_length == 256) return -13;
    size = ((unsigned)environment[0] << 24) | ((unsigned)environment[1] << 16) |
        ((unsigned)environment[2] << 8) | environment[3];
    if (size < 6 || size > ENVIRONMENT_LIMIT) return -13;
    for (start = 4; start < size && environment[start]; start = end + 1) {
        for (end = start; end < size && environment[end]; ++end) {}
        if (end == size) return -13;
        /* The complete requested name may itself contain '='. */
        if (end - start <= name_length) continue;
        separator = start + name_length;
        if (environment[separator] != '=') continue;
        for (i = 0; i < name_length && environment[start + i] == (unsigned char)name[i]; ++i) {}
        if (i != name_length) continue;
        length = end - separator - 1;
        if (length > 255) return -13;
        for (i = 0; i <= length; ++i) value[i] = environment[separator + 1 + i];
        for (i = 0; i <= length; ++i) output[i] = value[i];
        return 0;
    }
    return start < size ? -1 : -13;
}
#endif
