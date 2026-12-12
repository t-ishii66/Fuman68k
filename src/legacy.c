/* Original legacy console adapters over the public-facing handle layer. */
#include "console.h"
#include "files.h"

static int file_output_ready(void)
{
    int info = dos_ioctrl(0, 1);
    if (info < 0 || (info & 0x8000)) return -12;
    return dos_output_access(1);
}
int dos_legacy_putchar(unsigned character)
{
    unsigned char byte = (unsigned char)character;
    int status, info = dos_ioctrl(0, 1) & ~32;
    if (info == 0x80c2 || info == 0x80c3) {
        if (info == 0x80c3) {
            status = dos_output_access(1);
            if (status) return status == -12 ? 0 : status;
        }
        return console_putchar(byte);
    }
    status = file_output_ready();
    if (status) return status == -12 ? 0 : status;
    status = dos_write(1, &byte, 1);
    return status < 0 ? status : 0;
}
int dos_legacy_print(const char *text)
{
    unsigned length;
    int status, info = dos_ioctrl(0, 1) & ~32;
    if (info == 0x80c2 || info == 0x80c3) {
        /* Public normal/raw console probes agree even with RTS IOCS hooks. */
        if (!*text) return 9;
        if (info == 0x80c3) {
            status = dos_output_access(1);
            if (status) return status == -12 ? 0 : status;
        }
        return console_print(text);
    }
    /* NUL still returns the public empty-PRINT value with read-only access. */
    if (info == 0x80c4 && !*text) return 9;
    status = file_output_ready();
    if (status) return status == -12 ? 0 : status;
    for (length = 0; text[length]; ++length) {}
    /* Empty PRINT is not WRITE(0): it must not truncate the current file. */
    if (!length) return 9; /* Observed public D0 for empty file PRINT. */
    status = dos_write(1, (const unsigned char *)text, length);
    return status < 0 ? status : 0;
}

int dos_legacy_read(unsigned mode)
{
    int character;
    for (;;) {
        do { character = dos_fgetc(0); } while (character == 0 || character == -1);
        /* Public probes observe a non-returning wait at file EOF. Retry only
           EOF; genuine handle/media errors must still leave this adapter. */
        /* Human68k public CON GETCHAR probe: ^C terminates this process,
           EXEC returns $200 to its immediate parent. Raw APIs are separate. */
        /* mode0: INKEY; mode1: GETCHAR echo/break; mode2: GETC break only. */
        if (mode && character == 3) {
            int info = dos_ioctrl(0, 0) & ~32;
            if (mode == 2 || info == 0x80c1 || info == 0x80c3) {
                if (dos_break_mode() == 2U) continue;
                console_puts("^C\r\n");
                dos_console_break();
            }
        }
        break;
    }
    if (mode == 1 && character > 0) dos_legacy_putchar((unsigned)character);
    return character;
}

/* Public file-GETS width probes include $80 and $FD..FF as wide leads.
 * This is the observed editor rule, not strict Shift-JIS validation. */
static int file_gets_wide_lead(unsigned byte)
{
    return (byte >= 0x80 && byte <= 0x9f) || byte >= 0xe0;
}
static int file_gets_double_column(unsigned byte)
{
    return (byte >= 0x81 && byte <= 0x9f) || (byte >= 0xe0 && byte <= 0xef);
}
static unsigned file_gets_last_width(const unsigned char *line, unsigned length)
{
    unsigned at = 0, last = 0;
    while (at < length) {
        last = at;
        at += file_gets_wide_lead(line[at]) && at + 1 < length ? 2 : 1;
    }
    return length - last;
}
static void file_gets_complete(unsigned char *buffer, const unsigned char *line,
                               unsigned length)
{
    unsigned i;
    buffer[1] = (unsigned char)length;
    for (i = 0; i < length; ++i) buffer[2 + i] = line[i];
    buffer[2 + length] = 0;
}
static int legacy_read_line(unsigned char *buffer, int no_break)
{
    int info = dos_ioctrl(0, 0);
    unsigned limit, length = 0;
    unsigned char line[256];
    if (info < 0) return info;
    /* GETS keeps editing and cancellation semantics with either raw setting. */
    int console = (info & ~32) == 0x80c1 || (info & ~32) == 0x80c3;
    if (console && !no_break)
        return dos_console_gets(buffer);
    if ((info & 0x8000) && !console) return -1; /* Other devices remain unsupported. */
    limit = buffer[0];
    buffer[1] = buffer[2] = 0;
    for (;;) {
        int character = dos_fgetc(0);
        /* EOF waits without returning a partial line, as observed on Human68k. */
        if (character == -1) continue;
        if (character < 0) {
            file_gets_complete(buffer, line, length);
            return length ? (int)length : character;
        }
        if (character == '\r') {
            file_gets_complete(buffer, line, length);
            dos_legacy_putchar('\r');
            return (int)length;
        }
        if (character == '\n') continue;
        if (character == 8) {
            if (length) {
                unsigned width = file_gets_last_width(line, length), columns, i;
                length -= width;
                columns = width == 2 && file_gets_double_column(line[length]) ? 2 : 1;
                if (console && width == 1 && line[length] == 3) columns = 2;
                buffer[1] = (unsigned char)length;
                for (i = 0; i < columns; ++i) {
                    dos_legacy_putchar(8);
                    dos_legacy_putchar(' ');
                    dos_legacy_putchar(8);
                }
            }
            continue;
        }
        if (length >= limit ||
            (file_gets_wide_lead((unsigned)character) && limit - length < 2)) {
            dos_legacy_putchar(7);
            continue;
        }
        line[length++] = (unsigned char)character;
        buffer[1] = (unsigned char)length;
        if (console && character == 3) {
            dos_legacy_putchar('^');
            dos_legacy_putchar('C');
        } else dos_legacy_putchar((unsigned)character);
    }
}

int dos_legacy_gets(unsigned char *buffer)
{
    return legacy_read_line(buffer, 0);
}

int dos_legacy_getss(unsigned char *buffer)
{
    /* Raw handle input avoids cancellation without changing global BREAKCK.
       Share the observed file editor, including waiting for CR after overflow. */
    return legacy_read_line(buffer, 1);
}

int dos_legacy_keysns(void)
{
    int info = dos_ioctrl(0, 0);
    if (info < 0) return info;
    if ((info & ~32) == 0x80c1 || (info & ~32) == 0x80c3)
        return dos_console_keysns();
    /* Ordinary file input is ready even at EOF. Other devices are local -1. */
    return -1;
}

int dos_legacy_inpout(unsigned mode)
{
    unsigned character = mode & 255;
    int info, result;
    if (character < 0xfe) {
        dos_legacy_putchar(character);
        return 0;
    }
    info = dos_ioctrl(0, 0);
    if (info < 0) return info;
    if ((info & ~32) == 0x80c1 || (info & ~32) == 0x80c3)
        return dos_console_inpout(character);
    if (info & 0x8000) return -1;
    /* Observed file FE is a constant, not a peek at the next byte. */
    if (character == 0xfe) return 0x20;
    result = dos_fgetc(0);
    /* EOF maps to zero. Other read failures use the same local policy. */
    return result < 0 ? 0 : result;
}

/* Public handle-based character services; FGETS is distinct from edited GETS. */
int dos_fputc(unsigned character, unsigned handle)
{
    unsigned char byte = (unsigned char)character;
    return dos_write(handle, &byte, 1);
}
int dos_fputs(const char *text, unsigned handle)
{
    unsigned length;
    int status;
    /* Public empty-string cases bypass even invalid/closed handle checks.
       Never turn this operation into WRITE(0), which would truncate. */
    if (!text[0]) return 0;
    status = dos_output_access(handle);
    if (status) return status;
    for (length = 0; text[length]; ++length) {}
    return dos_write(handle, (const unsigned char *)text, length);
}
int dos_fgets(unsigned char *buffer, unsigned handle)
{
    int info = dos_ioctrl(0, handle);
    unsigned limit, length = 0;
    unsigned char line[256];
    /* Descriptor errors leave the caller's buffer untouched, even at max0. */
    if (info < 0) return info;
    limit = buffer[0];
    if (info == 0x80c1 || info == 0x80c3) {
        int result;
        /* Public CON input is edited, echoes and waits for Return even at
           capacity zero/full. Stage it so a Ctrl-C callback sees no data
           copied into the caller's buffer before normal completion. */
        buffer[1] = 0;
        result = console_read_line((char *)line, limit, CONSOLE_LINE_GETS);
        console_puts("\r");
        file_gets_complete(buffer, line, (unsigned)result);
        return result;
    }
    if ((info & 0x8000) && info != 0x80c2 && info != 0x80e1 &&
        info != 0x80e2 && info != 0x80e3 &&
        (info & ~32) != 0x80c4) return -1; /* Other devices. */
    buffer[1] = buffer[2] = 0;
    while (length < limit) {
        /* The handle layer supplies raw CON bytes as well as ordinary files. */
        int character = dos_fgetc(handle);
        if (character < 0) {
            int result = length ? (int)length : character;
            file_gets_complete(buffer, line, length);
            if (result == -1) buffer[1] = 255; /* public EOF sentinel */
            return result;
        }
        if (character == '\r') continue;
        if (character == '\n') break;
        line[length++] = (unsigned char)character;
    }
    file_gets_complete(buffer, line, length);
    return (int)length;
}
