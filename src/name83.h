#ifndef FUMAN_NAME83_H
#define FUMAN_NAME83_H
#include "human_name.h"
/* One mounted volume, with its current directory fixed at root. */
static inline int file_root_leaf(const char *path, unsigned drive, const char **leaf)
{
    unsigned i, consumed = 0;
    if (path[0] && path[1] == ':') {
        unsigned char c = (unsigned char)path[0];
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 'A' || c > 'Z') return -15;
        if ((unsigned)(c - 'A') != drive) return -15;
        path += 2;
    }
    for (;;) {
        if (*path == '\\') { ++path; ++consumed; }
        else if (path[0] == '.' && path[1] == '\\') { path += 2; consumed += 2; }
        else break;
        if (consumed >= 64) return -3;
    }
    for (i = 0; i < 256; ++i) {
        if (!path[i]) { *leaf = path; return 0; }
        if (path[i] == '\\' || path[i] == '/' || path[i] == ':') return -3;
    }
    return -3;
}
/* Original bounded ASCII 8.3 parsers, shared by shell and file services. */
static inline int file_name83(const char *name, unsigned char out[11])
{
    unsigned i, n = 0, field = 0;
    for (i = 0; i < 11; ++i) out[i] = ' ';
    for (i = 0; i <= 12; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (!c) return n != 0;
        if (c == '.' && !field && n) { field = 8; n = 0; continue; }
        if (c >= 'a' && c <= 'z') c -= 32;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '_' || c == '-') || n >= (field ? 3U : 8U)) return 0;
        out[field + n++] = c;
    }
    return 0;
}
/* Case folding is for lookup; physical names retain caller ASCII case. */
static inline unsigned char file_ascii_fold(unsigned char c)
{
    return c >= 'a' && c <= 'z' ? (unsigned char)(c - 32) : c;
}
static inline int file_name83_preserve(const char *name, unsigned char out[11])
{
    unsigned i, field = 0, n = 0;
    if (!file_name83(name, out)) return 0;
    for (i = 0; name[i]; ++i) {
        if (name[i] == '.') { field = 8; n = 0; }
        else out[field + n++] = (unsigned char)name[i];
    }
    return 1;
}
/* Root-based paths for read services; current-directory semantics follow in A3. */
static inline int file_path_leaf(const char *path, unsigned drive, const char **leaf)
{
    unsigned i;
    const char *start;
    /* Reuse drive and leading-root validation without rejecting later separators. */
    if (path[0] && path[1] == ':') {
        unsigned char c = (unsigned char)path[0];
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 'A' || c > 'Z' || (unsigned)(c - 'A') != drive) return -15;
        path += 2;
    }
    start = path;
    for (i = 0; i < 256; ++i) {
        if (!path[i]) break;
        if(human_name_lead((unsigned char)path[i])){if(i+1>=256||!path[i+1])return -3;++i;continue;}
        if (path[i] == ':') return -3;
    }
    if (i == 256) return -3;
    while (human_path_separator((unsigned char)*path) || (path[0] == '.' && human_path_separator((unsigned char)path[1]))) {
        path += *path == '.' ? 2 : 1;
        if (path - start >= 64) return -3;
    }
    *leaf = path;
    return 0;
}
/* 0 invalid component, 1 final component, 2 intermediate component. */
static inline int file_path_component(const char *path, unsigned char out[11],
                                      const char **next)
{
    char part[13];
    unsigned n = 0;
    while (path[n] && path[n] != '\\') {
        if (n == 12) return 0;
        part[n] = path[n];
        ++n;
    }
    part[n] = 0;
    if (!file_name83(part, out)) return 0;
    *next = path + n;
    if (path[n] == '\\') { ++*next; return 2; }
    return 1;
}
static inline int file_pattern83(const char *name, unsigned char out[11])
{
    unsigned i, n = 0, field = 0, star = 0;
    unsigned exact;
    for (exact = 0; exact < 23 && name[exact]; ++exact)
        if (name[exact] == '*' || name[exact] == '?') break;
    if (exact < 23 && !name[exact]) return human_name_parse_key(name,out);
    for (i = 0; i < 11; ++i) out[i] = ' ';
    if (name[0] == '*' && !name[1]) {
        for (i = 0; i < 11; ++i) out[i] = '?';
        return 1;
    }
    for (i = 0; i <= 12; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (!c) return n != 0;
        if (c == '.' && !field && n) { field = 8; n = 0; star = 0; continue; }
        if (star) return 0;
        if (c == '*') {
            while (n < (field ? 3U : 8U)) out[field + n++] = '?';
            star = 1; continue;
        }
        if (c >= 'a' && c <= 'z') c -= 32;
        if (!(human_name_single(c) || c == '?') || n >= (field ? 3U : 8U)) return 0;
        out[field + n++] = c;
    }
    return 0;
}
#endif
