/* Original bounded ASCII editing shared by shell and console services.
 * Caller provides limit+1 bytes and a length in 0..limit.
 */
#ifndef FUMAN_LINE_INPUT_H
#define FUMAN_LINE_INPUT_H
static int line_edit(char *line, unsigned *length, unsigned limit,
                     unsigned char key, int allow_cancel)
{
    if (key == '\r' || key == '\n') return 1;
    if (allow_cancel && (key == 3 || key == 27)) {
        *length = 0; line[0] = 0; return 2;
    }
    if (key == 8 || key == 127) {
        if (!*length) return -1;
        line[--*length] = 0; return 0;
    }
    if (key < 32 || key > 126 || *length >= limit) return -1;
    line[(*length)++] = (char)key; line[*length] = 0;
    return 0;
}
#endif
