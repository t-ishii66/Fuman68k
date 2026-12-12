/* Independently authored NAMECK expansion; no filesystem mutation. */
#ifndef FUMAN_NAMECHECK_H
#define FUMAN_NAMECHECK_H
#include "human_name.h"
#define FILE_NAMECHECK_BYTES 91
static inline unsigned namecheck_width(const char *s, unsigned available)
{
    unsigned char c = (unsigned char)s[0], tail;
    if (!available || !c) return 0;
    if (c < 128 || (c >= 0xa0 && c <= 0xdf)) return 1;
    if (!human_name_lead(c) || available < 2)
        return 0;
    tail = (unsigned char)s[1];
    return human_name_tail(tail,1) ? 2 : 0;
}
static inline int namecheck_character(unsigned char c)
{
    return ((c >= 33 && c < 127) || (c >= 0xa0 && c <= 0xdf)) && c != '"' && c != ':' && c != '<' &&
        c != '>' && c != '|' && c != '/' && c != '\\';
}
static int namecheck_field(const char *s, unsigned count, unsigned char *out,
    unsigned capacity, unsigned star_limit)
{
    unsigned i, n = 0, wildcards = 0;
    for (i = 0; i < count; ++i) {
        unsigned char c = (unsigned char)s[i];
        unsigned width = namecheck_width(s + i, count - i);
        if (!width) return -13;
        if (width == 2) {
            if (n + 2 > capacity) return -13;
            out[n++] = c; c = (unsigned char)s[++i];
            if (c != '*' && c != '?') { out[n++] = c; continue; }
        }
        if (c == '*') {
            if (i + 1 != count) return -13;
            if (n < star_limit) wildcards += star_limit - n;
            while (n < capacity) out[n++] = '?';
        } else {
            if (c == ' ') {
                unsigned j = i;
                while (j < count && s[j] == ' ') ++j;
                if (j != count) return -13;
                break;
            }
            if (!namecheck_character(c) || c == '.' || n == capacity) return -13;
            if (c == '?') ++wildcards;
            out[n++] = c;
        }
    }
    while (n && out[n-1] == ' ') --n;
    out[n] = 0;
    return (int)wildcards;
}
/* current is the logical CURDIR without its leading/root separator. On error
 * leave the caller buffer intact. Undefined NUL suffix bytes are zero on success.
 * Unmeasured syntax and malformed multibyte input remain separate work. */
static int file_namecheck(const char *input, const char *current, unsigned drive,
    unsigned char output[FILE_NAMECHECK_BYTES])
{
    unsigned char result[FILE_NAMECHECK_BYTES];
    unsigned i, input_length, path_length = 1, requested = drive;
    const char *p, *leaf, *dot = 0;
    unsigned leaf_length, base_length, extension_length = 0;
    int name_wildcards, extension_wildcards = 0;
    if (!input || !current || !output || drive >= 26) return -13;
    for (input_length = 0; input_length < 256 && input[input_length]; ++input_length) {}
    if (input_length == 256) return -13;
    for (i = 0; i < FILE_NAMECHECK_BYTES; ++i) result[i] = 0;
    result[2] = '\\';
    p = input;
    if (input_length >= 2 && p[1] == ':') {
        unsigned char c = (unsigned char)p[0];
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 'A' || c > 'Z') return -15;
        requested = c - 'A'; p += 2;
    }
    result[0] = (unsigned char)('A' + requested); result[1] = ':';
    if (*p == '\\') {
        ++p;
        while (*p == '\\') {
            if (path_length == 64) return -13;
            result[2 + path_length++] = '\\';
            ++p;
        }
    } else {
        /* Only the mounted drive has a maintained per-drive current directory. */
        if (requested != drive) return -15;
        unsigned separator = 1;
        for (i = 0; current[i]; ++i) {
            unsigned char c = (unsigned char)current[i];
            unsigned width = namecheck_width(current + i, i < 63 ? 63 - i : 0);
            if (!width) return -13;
            if (width == 2) {
                if (path_length + 2 > 64) return -13;
                result[2 + path_length++] = c;
                result[2 + path_length++] = (unsigned char)current[++i];
                separator = 0;
                continue;
            }
            if (i >= 63 || (c != '\\' && (!namecheck_character(c) || c == '*' || c == '?')) ||
                path_length >= 64) return -13;
            result[2 + path_length++] = c;
            separator = c == '\\';
        }
        if (path_length > 1 && !separator) {
            if (path_length == 64) return -13;
            result[2 + path_length++] = '\\';
        }
    }
    for (;;) {
        unsigned n = 0, j;
        while (p[n] && p[n] != '\\') {
            unsigned width = namecheck_width(p + n, input_length - (unsigned)(p - input) - n);
            if (!width) return -13;
            n += width;
        }
        if (!p[n]) { leaf = p; leaf_length = n; break; }
        if (n == 1 && p[0] == '.') {
            /* The existing logical path remains unchanged. */
        } else if (n == 2 && p[0] == '.' && p[1] == '.') {
            if (path_length == 1) return -13;
            unsigned previous = 1;
            for (j = 1; j < path_length - 1;) {
                unsigned width = namecheck_width((const char *)result + 2 + j, path_length - j);
                if (!width) return -13;
                if (width == 1 && result[2 + j] == '\\') previous = j + 1;
                j += width;
            }
            path_length = previous;
        } else {
            if (!n || n + 1 > 64 - path_length) return -13;
            for (j = 0; j < n; ++j) {
                unsigned char c = (unsigned char)p[j];
                unsigned width = namecheck_width(p + j, n - j);
                if (width == 2) {
                    result[2 + path_length++] = c;
                    result[2 + path_length++] = (unsigned char)p[++j];
                    continue;
                }
                if (!namecheck_character(c) || c == '*' || c == '?') return -13;
                result[2 + path_length++] = c;
            }
            result[2 + path_length++] = '\\';
        }
        p += n + 1;
    }
    /* Dot-parent processing can shorten a previously copied path. */
    for (i = path_length; i < 65; ++i) result[2 + i] = 0;
    for (i = 0; i < leaf_length;) {
        unsigned width = namecheck_width(leaf + i, leaf_length - i);
        if (!width) return -13;
        if (width == 1 && leaf[i] == '.') {
            if (dot) return -13;
            dot = leaf + i;
        }
        i += width;
    }
    base_length = dot ? (unsigned)(dot - leaf) : leaf_length;
    if (dot) extension_length = leaf_length - base_length - 1;
    if (base_length > 18 || extension_length > 3 || (!base_length && leaf_length)) return -13;
    name_wildcards = namecheck_field(leaf, base_length, result + 67, 18, 8);
    if (name_wildcards < 0) return name_wildcards;
    if (dot) {
        result[86] = '.';
        extension_wildcards = namecheck_field(dot + 1, extension_length, result + 87, 3, 3);
        if (extension_wildcards < 0) return extension_wildcards;
    }
    for (i = 0; i < FILE_NAMECHECK_BYTES; ++i) output[i] = result[i];
    return leaf_length ? name_wildcards + extension_wildcards : 255;
}
#define FILE_NAMESTS_BYTES 88
/* NAMESTS shares the lexical expansion, with its distinct public88-byte
 * fixed-width fields and wildcard count byte. D0 is zero on success. */
static inline int file_namests(const char *input, const char *current, unsigned drive,
    unsigned char output[FILE_NAMESTS_BYTES])
{
    unsigned char expanded[FILE_NAMECHECK_BYTES];
    unsigned i;
    int status;
    if (!output) return -13;
    status = file_namecheck(input, current, drive, expanded);
    if (status < 0) return status;
    for (i = 0; i < FILE_NAMESTS_BYTES; ++i) output[i] = 0;
    output[0] = (unsigned char)status; output[1] = expanded[0] - 'A';
    for (i = 0; i < 65; ++i) output[2 + i] = expanded[2 + i];
    for (i = 0; i < 8; ++i) output[67 + i] = ' ';
    for (i = 0; i < 3; ++i) output[75 + i] = ' ';
    for (i = 0; i < 18 && expanded[67 + i]; ++i)
        output[i < 8 ? 67 + i : 78 + i - 8] = expanded[67 + i];
    if (expanded[86] == '.')
        for (i = 0; i < 3 && expanded[87 + i]; ++i) output[75 + i] = expanded[87 + i];
    return 0;
}
#endif
