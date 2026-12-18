/* Independently authored Human filename storage. Public comparison: filename18.
 * Logical form: base18 + extension3, space padded; physical extra base bytes
 * are NUL padded at entry12..21. Attributes and timestamps are never touched. */
#ifndef FUMAN_HUMAN_NAME_H
#define FUMAN_HUMAN_NAME_H
#define HUMAN_NAME_BYTES 21
/* Fuman accepts both ASCII separators; call only outside a DBCS pair. */
static inline int human_path_separator(unsigned char c)
{ return c == '\\' || c == '/'; }
static inline int human_name_sjis_lead(unsigned char c)
{
    return (c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc);
}
/* Public filesystem byte policy is broader than encoded Shift-JIS. */
static inline int human_name_lead(unsigned char c)
{
    return (c >= 0x80 && c <= 0x9f) || c >= 0xe0;
}
static inline int human_name_tail(unsigned char c, int pattern)
{
    return c >= 0x20 && c != '.' && c != ':' &&
        (pattern || (c != '*' && c != '?'));
}
static inline int human_name_single(unsigned char c)
{
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') || c == 0x7f || (c >= 0xa0 && c <= 0xdf)) return 1;
    /* Fifteen public CREATE/OPEN punctuation characters, independently tested. */
    switch (c) {
    case '!': case '#': case '$': case '%': case '&': case '(': case ')':
    case '-': case '@': case '^': case '_': case '`': case '{': case '}': case '~': return 1;
    default: return 0;
    }
}
static inline int human_name_encode(const char *input, unsigned char out[HUMAN_NAME_BYTES])
{
    unsigned char value[HUMAN_NAME_BYTES];
    unsigned i = 0, n = 0, field = 0, j;
    for (j = 0; j < HUMAN_NAME_BYTES; ++j) value[j] = ' ';
    while (i < 23) {
        unsigned char c = (unsigned char)input[i];
        unsigned limit = field ? 3 : 18;
        if (!c) {
            if (!n) return 0;
            for (j = 0; j < HUMAN_NAME_BYTES; ++j) out[j] = value[j];
            return 1;
        }
        if (c == '.' && !field && n) { field = 18; n = 0; ++i; continue; }
        if (human_name_lead(c)) {
            unsigned char tail;
            if (i + 1 >= 23 || n + 2 > limit) return 0;
            tail = (unsigned char)input[i+1];
            if (!human_name_tail(tail,0)) return 0;
            value[field+n++] = c; value[field+n++] = tail; i += 2;
        } else {
            if (c == ' ' && n) {
                unsigned end = i;
                while (end < 23 && input[end] == ' ') ++end;
                if (end == 23 || (input[end] && (field || input[end] != '.'))) return 0;
                i = end; continue;
            }
            if (!human_name_single(c) || n == limit) return 0;
            value[field+n++] = c; ++i;
        }
    }
    return 0;
}
static inline void human_name_store(unsigned char entry[32], const unsigned char name[HUMAN_NAME_BYTES])
{
    unsigned i;
    for (i = 0; i < 8; ++i) entry[i] = name[i];
    for (i = 0; i < 3; ++i) entry[8+i] = name[18+i];
    for (i = 0; i < 10; ++i) entry[12+i] = name[8+i] == ' ' ? 0 : name[8+i];
    if (entry[0] == 0xe5) entry[0] = 5;
}
static inline void human_name_load(const unsigned char entry[32], unsigned char name[HUMAN_NAME_BYTES])
{
    unsigned i;
    for (i = 0; i < 8; ++i) name[i] = entry[i];
    for (i = 0; i < 10; ++i) name[8+i] = entry[12+i] ? entry[12+i] : ' ';
    for (i = 0; i < 3; ++i) name[18+i] = entry[8+i];
    if (name[0] == 5) name[0] = 0xe5;
}
/* Fold ASCII only outside a two-byte character, including a trail at byte8. */
static inline int human_name_equal_field(const unsigned char *a, const unsigned char *b, unsigned count)
{
    unsigned i, trail_a = 0, trail_b = 0;
    for (i = 0; i < count; ++i) {
        unsigned char x = a[i], y = b[i];
        if (!trail_a && x >= 'a' && x <= 'z') x -= 32;
        if (!trail_b && y >= 'a' && y <= 'z') y -= 32;
        if (x != y) return 0;
        trail_a = !trail_a && human_name_lead(a[i]);
        trail_b = !trail_b && human_name_lead(b[i]);
    }
    return 1;
}
static inline int human_name_equal(const unsigned char *a, const unsigned char *b, int full)
{
    return human_name_equal_field(a,b,full ? 18 : 8) && human_name_equal_field(a+18,b+18,3);
}
/* Keep the legacy cookie/key width for standard eight-byte matching. */
static inline void human_name_key(const unsigned char name[HUMAN_NAME_BYTES], unsigned char key[11])
{
    unsigned i;
    for (i = 0; i < 8; ++i) key[i] = name[i];
    for (i = 0; i < 3; ++i) key[8+i] = name[18+i];
    if (key[0] == 0xe5) key[0] = 5;
}
static inline unsigned human_name_text(const unsigned char name[HUMAN_NAME_BYTES], char out[23])
{
    unsigned base = 18, ext = 3, i, n = 0;
    while (base && name[base-1] == ' ') --base;
    while (ext && name[18+ext-1] == ' ') --ext;
    for (i = 0; i < base; ++i) out[n++] = (char)name[i];
    if (ext) {
        out[n++] = '.';
        for (i = 0; i < ext; ++i) out[n++] = (char)name[18+i];
    }
    out[n] = 0;
    return n;
}
/* Scan a bounded component without mistaking a DBCS trail 5c for a separator.
 * Success returns bytes before separator/NUL, or -1 on malformed/overlong input.
 * Does not accept dot-parent syntax; the path normalizer handles it separately. */
static inline int human_name_component_bytes(const char *path, unsigned available)
{
    unsigned n = 0;
    while (n < available) {
        unsigned char c = (unsigned char)path[n];
        if (!c || human_path_separator(c)) return (int)n;
        if (human_name_lead(c)) {
            unsigned char tail;
            if (n + 1 >= available) return -1;
            tail = (unsigned char)path[n+1];
            if (!human_name_tail(tail,1)) return -1;
            n += 2;
        } else ++n;
    }
    return -1;
}
static inline int human_name_parse_key(const char *text, unsigned char key[11])
{
    unsigned char name[HUMAN_NAME_BYTES];
    if (!human_name_encode(text,name)) return 0;
    human_name_key(name,key); return 1;
}
static inline int human_name_parse_entry(const char *text, unsigned char entry[32])
{
    unsigned char name[HUMAN_NAME_BYTES];
    if (!human_name_encode(text,name)) return 0;
    human_name_store(entry,name); return 1;
}
static inline int human_name_key_lead(unsigned char c,unsigned index)
{
    return human_name_lead(c) || (!index && c==5);
}
static inline int human_name_key_equal(const unsigned char *a, const unsigned char *b)
{
    unsigned i,trail_a=0,trail_b=0;
    for(i=0;i<11;++i) {
        unsigned char x=a[i],y=b[i];
        if(i==8) trail_a=trail_b=0;
        if(!trail_a && x>='a' && x<='z') x-=32;
        if(!trail_b && y>='a' && y<='z') y-=32;
        if(x!=y) return 0;
        trail_a=!trail_a && human_name_key_lead(a[i],i);
        trail_b=!trail_b && human_name_key_lead(b[i],i);
    }
    return 1;
}

/* Called only after bounded path validation. */
static inline const char *human_path_leaf(const char *path)
{
    const char *leaf = path;
    while (*path) {
        if (human_name_lead((unsigned char)*path) && path[1]) path += 2;
        else if (human_path_separator((unsigned char)*path++)) leaf = path;
    }
    return leaf;
}
static inline int human_path_component(const char *path, unsigned char key[11], const char **next)
{
    char part[23];unsigned i;int n = human_name_component_bytes(path,23);
    if (n < 1 || n > 22) return 0;
    for (i = 0; i < (unsigned)n; ++i) part[i] = path[i];
    part[n] = 0;
    if (!human_name_parse_key(part,key)) return 0;
    *next = path+n;
    if (human_path_separator((unsigned char)path[n])) { ++*next; return 2; }
    return 1;
}
#endif
