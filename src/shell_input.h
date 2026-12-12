/* Original, bounded ASCII monitor input. No Human68k shell implementation. */
#ifndef FUMAN_SHELL_INPUT_H
#define FUMAN_SHELL_INPUT_H
#include "monitor_input.h"
#include "human_pattern.h"
#include "name83.h"
#define SHELL_LINE_MAX 63

enum shell_kind { SHELL_EMPTY, SHELL_HELP, SHELL_VER, SHELL_RUN, SHELL_DIR, SHELL_TYPE, SHELL_CD, SHELL_SET, SHELL_INVALID };

/* Return 1 on Enter, 2 on cancellation, -1 on a rejected/full input byte. */
static int shell_edit(char *line, unsigned *length, unsigned char key)
{
    return monitor_line_edit(line, length, SHELL_LINE_MAX, key);
}

static char shell_upper(char c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int shell_word(const char *p, unsigned length, const char *word)
{
    unsigned i;
    for (i = 0; i < length; ++i)
        if (!word[i] || shell_upper(p[i]) != word[i]) return 0;
    return word[length] == 0;
}
static int shell_name(const char *p, unsigned length, char *name)
{
    char text[23];unsigned char key[11];unsigned i, trail = 0;
    if(!length || length>22) return 0;
    for(i=0;i<length;++i) text[i]=p[i];
    if(!(length>2 && text[length-2]=='.' &&
         (shell_upper(text[length-1])=='X' || shell_upper(text[length-1])=='R'))) {
        if(length>18) return 0;
        text[length++]='.';text[length++]='X';
    }
    text[length]=0;
    if(!human_name_parse_key(text,key)) return 0;
    for(i=0;i<11;++i) {
        if(i==8) trail=0;
        name[i]=(char)(trail ? key[i] : (unsigned char)shell_upper((char)key[i]));
        trail=!trail && human_name_key_lead(key[i],i);
    }
    name[11]=0;return 1;
}
/* name has SHELL_LINE_MAX+1 bytes; availability is checked by the DOS layer. */
static int shell_file_argument(const char *p, unsigned length, char *name, int wildcard, int directory)
{
    unsigned char encoded[11];
    unsigned i, drive = 0;
    const char *leaf;
    if (!length || length > SHELL_LINE_MAX) return 0;
    for (i = 0; i < length; ++i) {
        if (human_name_lead((unsigned char)p[i]) && i+1 < length) {
            name[i]=p[i];++i;name[i]=p[i];
        } else name[i]=shell_upper(p[i]);
    }
    name[length] = 0;
    if (length > 1 && name[1] == ':' && name[0] >= 'A' && name[0] <= 'Z')
        drive = (unsigned)(name[0] - 'A');
    if (file_path_leaf(name, drive, &leaf)) return 0;
    if (wildcard && (!*leaf || !*human_path_leaf(leaf))) {
        if (length + 3 > SHELL_LINE_MAX) return 0;
        name[length++] = '*'; name[length++] = '.'; name[length++] = '*';
        name[length] = 0;
    }
    if (directory && !*leaf) return 1;
    for (;;) {
        char component[23];
        unsigned n;
        int more,span=human_name_component_bytes(leaf,23);
        if(span<0 || span>22) return 0;
        n=(unsigned)span;
        for(i=0;i<n;++i) component[i]=leaf[i];
        component[n] = 0;
        more = leaf[n] != 0;
        if (!((n == 1 && component[0] == '.') ||
              (n == 2 && component[0] == '.' && component[1] == '.'))) {
            if (!(wildcard && !more ? human_pattern_compile(component, encoded)>=0 :
                                      human_name_parse_key(component, encoded))) return 0;
        }
        if (!more) return 1;
        leaf += n + 1;
        if (directory && !*leaf) return 1;
    }
}
static enum shell_kind shell_parse(const char *line, char *name)
{
    const char *first, *second;
    unsigned count = 0, a = 0, b = 0;
    name[0] = 0;
    /* Bound scanning even when a caller supplies a non-terminated buffer. */
    while (count <= SHELL_LINE_MAX && line[count]) ++count;
    if (count > SHELL_LINE_MAX) return SHELL_INVALID;
    while (*line == ' ') ++line;
    first = line;
    while (*line && *line != ' ') { ++a; ++line; }
    while (*line == ' ') ++line;
    second = line;
    if (shell_word(first, a, "SET")) {
        while (second[b]) { name[b] = second[b]; ++b; }
        name[b] = 0;
        return SHELL_SET;
    }
    while (*line && *line != ' ') { ++b; ++line; }
    while (*line == ' ') ++line;
    if (*line) return SHELL_INVALID;
    if (!a) return SHELL_EMPTY;
    else if (!b && shell_word(first, a, "HELP")) return SHELL_HELP;
    else if (!b && shell_word(first, a, "VER")) return SHELL_VER;
    else if (shell_word(first, a, "DIR")) {
        if (!b || shell_file_argument(second, b, name, 1, 0)) return SHELL_DIR;
    } else if (shell_word(first, a, "CD") || shell_word(first, a, "CHDIR")) {
        if (!b || shell_file_argument(second, b, name, 0, 1)) return SHELL_CD;
    } else if (shell_word(first, a, "TYPE")) {
        if (b && shell_file_argument(second, b, name, 0, 0)) return SHELL_TYPE;
    } else if (shell_word(first, a, "RUN") || shell_word(first, a, "R")) {
        if (!b || shell_name(second, b, name)) return SHELL_RUN;
    } else if (!b && shell_name(first, a, name)) return SHELL_RUN;
    return SHELL_INVALID;
}
#endif
