/* Original bounded path resolver. One mounted volume, standard Human filename components. */
#ifndef FUMAN_PATH_CORE_H
#define FUMAN_PATH_CORE_H
#include "file_core.h"
#define PATH_CURRENT_BYTES 64
#define PATH_INPUT_BYTES 256

/* Whole-component prefix, ASCII folded without changing SJIS trail bytes. */
static inline unsigned path_prefix_bytes(const char *prefix,const char *path)
{
    unsigned i=0,a,b;
    while(prefix[i]) {
        a=(unsigned char)prefix[i];b=(unsigned char)path[i];
        if(!b) return 0;
        if(human_name_lead(a)) {
            if(a!=b || !prefix[i+1] || prefix[i+1]!=path[i+1]) return 0;
            i+=2;continue;
        }
        if(a>='a' && a<='z') a-=32;
        if(b>='a' && b<='z') b-=32;
        if(human_path_separator(a)&&human_path_separator(b)) a=b='\\';
        if(a!=b) return 0;
        ++i;
    }
    return !path[i] || human_path_separator((unsigned char)path[i]) ? i : 0;
}

static int path_directory(const struct file_volume *v, const char *name, unsigned parent)
{
    const unsigned char *entry;
    struct directory_reader reader;
    unsigned short first;
    int status;
    if (!*name) return 0;
    status = file_find_mode(v, name, &entry, parent);
    if (status) return status == -2 ? -3 : status;
    if (!(entry[11] & 0x10)) return -3;
    first = fat_le16(entry + 26);
    if (first < 2 || first > v->layout.cluster_limit) return -13;
    reader.layout = &v->layout; reader.root = v->root; reader.fat = v->fat;
    reader.scratch = v->scratch; reader.read = v->read;
    return directory_chain_valid(&reader, first) ? 0 : -13;
}
/* Normalize dot components before lookup, as observed with Human68k CHDIR.
 * Output is temporary; callers commit a changed current directory only on success.
 */
static int path_normalize(const char *current, const char *input, unsigned drive,
    char output[PATH_INPUT_BYTES], int directory)
{
    const char *p = input;
    unsigned i, length = 0;
    for (i = 0; i < PATH_INPUT_BYTES && input[i]; ++i) {}
    if (i == PATH_INPUT_BYTES) return -3;
    if (p[0] && p[1] == ':') {
        unsigned char c = (unsigned char)p[0];
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 'A' || c > 'Z' || (unsigned)(c - 'A') != drive) return -15;
        p += 2;
    }
    for (i = 0; p[i]; ++i) {
        if (human_name_lead((unsigned char)p[i]) && p[i+1]) ++i;
        else if (p[i] == ':') return -13;
    }
    /* Public OPEN/CREATE/CHDIR reject repeated leading root separators. */
    if ((directory == 0 || directory == 1) && human_path_separator((unsigned char)p[0]) && human_path_separator((unsigned char)p[1])) return -3;
    if (!human_path_separator((unsigned char)*p)) {
        for (length = 0; current[length]; ++length) {
            if (length >= PATH_CURRENT_BYTES - 1) return -13;
            output[length] = current[length];
        }
    } else {
        while (human_path_separator((unsigned char)*p)) ++p;
    }
    output[length] = 0;
    while (*p) {
        char component[23];
        unsigned n;
        int span = human_name_component_bytes(p,23);
        unsigned char encoded[11];
        if (span < 0 || span > 22) return directory ? -3 : -13;
        n = (unsigned)span;
        for (i = 0; i < n; ++i) component[i] = p[i];
        component[n] = 0;
        p += n;
        if (!n) return -13;
        if (n == 1 && component[0] == '.') {
            /* Current directory is already validated. */
        } else if (n == 2 && component[0] == '.' && component[1] == '.') {
            if (!length) return -13;
            unsigned previous = 0;
            for (i = 0; i < length; ++i) {
                if (human_name_lead((unsigned char)output[i]) && i+1 < length) ++i;
                else if (output[i] == '\\') previous = i;
            }
            length = previous;
            output[length] = 0;
        } else {
            if (!human_name_parse_key(component, encoded)) {
                int wild=human_pattern_compile(component,encoded);
                if (wild<=0) return directory ? -3 : -13;
                if (!*p && directory!=3) return -13;
            }
            if (length + (length != 0) + n >= PATH_INPUT_BYTES) return -3;
            if (length) output[length++] = '\\';
            for (i = 0; i < n; ++i) {
                char c = component[i];
                output[length++] = c;
            }
            output[length] = 0;
        }
        if (*p) {
            ++p;
            if (!*p && !directory) return -13; /* A2 OPEN trailing separator. */
        }
    }
    return 0;
}
static int path_resolve(const struct file_volume *v, const char *current,
    const char *input, unsigned drive, char output[PATH_INPUT_BYTES], int directory)
{
    int status;
    if (!v->mounted) return -13;
    status=path_normalize(current,input,drive,output,directory);
    if(status) return status;
    /* mode 2 normalizes logical CURDIR without resolving a renamed ancestor. */
    return directory == 1 || directory == 3 ?
        path_directory(v, output, directory == 3) : 0;
}
static int path_change(const struct file_volume *v, char current[PATH_CURRENT_BYTES],
    const char *input, unsigned drive)
{
    char output[PATH_INPUT_BYTES];
    unsigned i;
    int status = path_resolve(v, current, input, drive, output, 1);
    if (status) return status;
    for (i = 0; output[i]; ++i) if (i >= PATH_CURRENT_BYTES - 1) return -13;
    for (i = 0; (current[i] = output[i]) != 0; ++i) {}
    return 0;
}
static int path_current(const char *current, unsigned requested, unsigned drive, char *output)
{
    unsigned i;
    if (requested && requested != drive + 1) return -15;
    for (i = 0; (output[i] = current[i]) != 0; ++i) {}
    return 0;
}
#endif
