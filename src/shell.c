#include "shell_input.h"
#include "console.h"
#include "files.h"
#include "exec.h"
#include "exec_data.h"
#include "shell_environment.h"
extern void loader_main(const char *name);

static void print_size(unsigned value)
{
    static const unsigned powers[] = {1000000000,100000000,10000000,1000000,100000,10000,1000,100,10,1};
    char output[11];
    unsigned i, n = 0;
    for (i = 0; i < 10; ++i) {
        unsigned digit = 0;
        while (value >= powers[i]) { value -= powers[i]; ++digit; }
        if (digit || n || i == 9) output[n++] = '0' + digit;
    }
    output[n] = 0; console_puts(output);
}
static int prepare_files(void)
{
    if (files_prepare() == 0) return 1;
    console_puts("Filesystem unavailable\r\n");
    return 0;
}
static void list_files(const char *pattern)
{
    unsigned char result[FILE_SEARCH_BYTES];
    char expanded[SHELL_LINE_MAX + 5];
    unsigned length;
    unsigned count = 0;
    int status;
    if (!prepare_files()) return;
    if (*pattern && dos_chmod(pattern, 0xffff) == 0x10) {
        for (length = 0; pattern[length]; ++length) expanded[length] = pattern[length];
        expanded[length++] = '\\'; expanded[length++] = '*';
        expanded[length++] = '.'; expanded[length++] = '*'; expanded[length] = 0;
        pattern = expanded;
    }
    status = dos_files(result, pattern[0] ? pattern : "*.*", 0x30);
    while (!status) {
        console_puts((const char *)result + 30); console_puts("  ");
        if (result[21] & 0x10) console_puts("<DIR>\r\n");
        else { print_size(search_be32(result + 26)); console_puts(" bytes\r\n"); }
        ++count;
        status = dos_nfiles(result);
    }
    if (status != -2 && status != -18) console_puts("Directory read failed\r\n");
    print_size(count); console_puts(" entries\r\n");
}
static void type_file(const char *name)
{
    unsigned char data[128];
    int handle, count;
    if (!prepare_files()) return;
    handle = dos_open(name, 0);
    if (handle < 0) { console_puts("Cannot open file\r\n"); return; }
    while ((count = dos_read(handle, data, sizeof data)) > 0) {
        if (dos_write(1, data, (unsigned)count) != count) {
            count = -1; break;
        }
    }
    dos_close(handle);
    if (count < 0) console_puts("Read failed\r\n");
}

void shell_main(void)
{
    char line[SHELL_LINE_MAX + 1];
    for (;;) {
        enum shell_kind command;
        char name[SHELL_LINE_MAX + 1];
        *(volatile unsigned *)0x3064 = 0;
        console_puts("Fuman68k> ");
        console_read_line(line, SHELL_LINE_MAX, 1);
        console_puts("\r\n");
        command = shell_parse(line, name);
        if (command == SHELL_HELP)
            console_puts("HELP  VER  RUN [NAME.X|NAME.R]  NAME.X  NAME.R  DIR [PATTERN]  TYPE NAME  CD [PATH]  SET [NAME[=VALUE]]\r\n");
        else if (command == SHELL_VER)
            console_puts("Fuman68k 0.01 - Human68k compatibility in development\r\n");
        else if (command == SHELL_RUN)
            loader_main(name[0] ? name : (const char *)0);
        else if (command == SHELL_DIR) {
            *(volatile unsigned *)0x3064 = 1;
            list_files(name);
        } else if (command == SHELL_CD) {
            char current[64];
            if (prepare_files()) {
                if (*name) {
                    if (dos_chdir(name)) console_puts("Cannot change directory\r\n");
                } else if (!dos_curdir(0, current)) {
                    console_puts("\\"); console_puts(current); console_puts("\r\n");
                }
            }
        } else if (command == SHELL_TYPE) {
            *(volatile unsigned *)0x3064 = 1;
            type_file(name);
        } else if (command == SHELL_SET) {
            if (shell_environment(name,exec_root_environment(),
                    EXEC_ROOT_ENVIRONMENT_BYTES,console_puts))
                console_puts("SET failed\r\n");
        } else if (command == SHELL_INVALID)
            console_puts("Invalid command or filename\r\n");
    }
}
