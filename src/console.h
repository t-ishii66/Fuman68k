#ifndef FUMAN_CONSOLE_H
#define FUMAN_CONSOLE_H
void console_puts(const char *text);
int console_print(const char *text);
int dos_legacy_putchar(unsigned character);
int dos_legacy_print(const char *text);
/* Internal mode: 0 INKEY, 1 GETCHAR, 2 GETC (break check without echo). */
int dos_legacy_read(unsigned mode);
unsigned dos_break_mode(void);
int dos_breakck(unsigned requested);
void dos_console_break(void) __attribute__((noreturn));
int dos_legacy_gets(unsigned char *buffer);
int dos_legacy_getss(unsigned char *buffer);
int dos_legacy_keysns(void);
int dos_legacy_consns(void);
int dos_legacy_inpout(unsigned mode);
int console_putchar(unsigned int character);
void console_putmes(unsigned attribute,unsigned x,unsigned y,unsigned width_minus_one,const char *text);
unsigned console_function_mode(void);
void console_function_screen(unsigned columns);
int console_function_control(unsigned requested);
void console_initialize(void);
int console_hendsp_control(unsigned mode,unsigned position,const unsigned char *text,unsigned process);
void console_hendsp_finish(unsigned process,int keep);
unsigned console_region_size(void);
int console_control_iocs(unsigned call, unsigned first, unsigned second, const char *text);
int console_getkey(void);
int console_peekkey(void);
int console_pending(void);
int console_peek_raw(void);
int console_poll_raw(void);
int dos_console_keysns(void);
int dos_console_inpout(unsigned int mode);
int console_read_raw(void);
int console_read_echo(void);
enum console_line_mode { CONSOLE_LINE_INPUT, CONSOLE_LINE_SHELL, CONSOLE_LINE_GETS, CONSOLE_LINE_READ };
int console_read_line(char *line, unsigned limit, int allow_cancel);
int dos_console_gets(unsigned char *buffer);
struct console_read_state {
    unsigned short position, length;
    unsigned char line[258];
};
void console_flush_input(struct console_read_state *state);
void dos_kflush_input(void);
void console_read_reset(struct console_read_state *state);
int dos_fnckey(unsigned mode, unsigned char *buffer);
int dos_keyctrl(unsigned mode,unsigned argument);
int dos_console_fgetc(void);
int dos_console_read_raw(unsigned char *buffer, unsigned count);
int dos_console_read(struct console_read_state *state, unsigned char *buffer, unsigned count);
int dos_console_write(const unsigned char *buffer, unsigned count);
#endif
