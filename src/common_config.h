/* Original bounded reader for the COMMON setting, not a CONFIG interpreter. */
#ifndef FUMAN_COMMON_CONFIG_H
#define FUMAN_COMMON_CONFIG_H
struct common_config_parser {
    char line[96];
    unsigned used, overflow, ended, bytes, previous_cr;
};
static unsigned common_config_upper(unsigned c)
{ return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int common_config_space(unsigned c) { return c == ' ' || c == '\t'; }
static void common_config_line(struct common_config_parser *p)
{
    const char *s = p->line, *key = "COMMON";
    unsigned value = 0;
    /* Public CONFIG directives begin in column zero. */
    while (*key && common_config_upper((unsigned char)*s) == (unsigned)*key) ++s, ++key;
    if (*key) return;
    while (common_config_space((unsigned char)*s)) ++s;
    if (*s++ != '=') return;
    /* The first COMMON directive wins, including zero or invalid arguments.
       Reuse the stream stop flag; this reader has no other CONFIG settings. */
    p->ended = 1;
    while (common_config_space((unsigned char)*s)) ++s;
    if (*s < '0' || *s > '9') return;
    while (*s >= '0' && *s <= '9') {
        unsigned digit = (unsigned)(*s++ - '0');
        if (value > 429496729U || (value == 429496729U && digit > 5U)) return;
        value = value * 10U + digit;
    }
    /* Public COMMON sizes are decimal KiB; trailing K/M/text is ignored. */
    if (value > (~0U >> 10)) return;
    p->bytes = value << 10;
}
static void common_config_finish(struct common_config_parser *p)
{
    if (p->ended) return;
    p->line[p->used] = 0;
    common_config_line(p);
    p->used = p->overflow = p->previous_cr = 0;
}
static void common_config_feed(struct common_config_parser *p, unsigned c)
{
    if (p->ended) return;
    if (c == 0 || c == 26) {
        common_config_finish(p);
        p->ended = 1;
    } else if (c == '\n' && p->previous_cr) {
        /* Public CONFIG lines use CRLF. Bare CR/LF remain in the line,
           so a stray LF cannot turn the following text into a directive. */
        common_config_finish(p);
    } else {
        if (p->used + 1 < sizeof p->line) p->line[p->used++] = (char)c;
        else p->overflow = 1;
        p->previous_cr = c == '\r';
    }
}
/* Reserve below the existing secondary workspace, above the shifted app stacks. */
static int common_pool_layout(unsigned end, unsigned bytes, unsigned stacks,
    unsigned floor, unsigned *limit, unsigned *base, unsigned *reserved)
{
    unsigned rounded;
    *limit = end; *base = *reserved = 0;
    if (!bytes) return 0;
    if (end < floor || bytes > end - floor || bytes > ~0U - 15U) return -8;
    rounded = (bytes + 15U) & ~15U;
    if (rounded > end - floor || end > ~0U - stacks) return -8;
    *limit = end - rounded; *base = *limit + stacks; *reserved = rounded;
    return 0;
}
#endif
