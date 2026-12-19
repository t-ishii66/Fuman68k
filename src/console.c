extern unsigned tasks_enabled __attribute__((weak));
extern void tasks_poll_idle(void) __attribute__((weak));
extern void tasks_terminal_wait(unsigned delay) __attribute__((weak));
#include "console.h"
#include "fep_bridge.h"
#include "terminal_bridge.h"
#pragma weak terminal_bridge_bound
#pragma weak terminal_bridge_get
#pragma weak terminal_bridge_peek
#pragma weak terminal_bridge_write
#pragma weak terminal_bridge_flush
extern unsigned files_process_id(void);
#include "monitor_input.h"
#include "function_keys.h"
#include "function_queue.h"
#include "function_row.h"
#include "keyboard_control.h"
#include "hendsp_core.h"

/* Optional bridge keeps the standalone console test/backend contract. */
#pragma weak fep_bridge_attached
#pragma weak fep_bridge_foreground
#pragma weak fep_bridge_pop
#pragma weak fep_bridge_push
#pragma weak fep_bridge_space
#pragma weak fep_bridge_flush
#pragma weak files_process_id
static unsigned input_owner;
static unsigned console_process(void){return files_process_id?files_process_id():0;}
static int console_terminal(void)
{return terminal_bridge_bound && terminal_bridge_bound(console_process());}
#ifndef FEP_CONSOLE_TEST
extern int console_physical_print(const char *text);
extern int console_physical_putchar(unsigned character);
extern int console_physical_control_iocs(unsigned call,unsigned first,unsigned second,const char *text);
extern void console_physical_putmes(unsigned attribute,unsigned x,unsigned y,unsigned width_minus_one,const char *text);
extern unsigned console_physical_region_size(void);
int console_putchar(unsigned character)
{
    unsigned char bytes[2];unsigned n=0;int result;
    if(!console_terminal())return console_physical_putchar(character);
    if(character&0xff00U)bytes[n++]=(unsigned char)(character>>8);
    bytes[n++]=(unsigned char)character;
    do {
        result=terminal_bridge_write(console_process(),bytes,n);
        if(result==FXT_FULL){if(tasks_terminal_wait)tasks_terminal_wait(10);else if(tasks_poll_idle)tasks_poll_idle();}
        else break;
    } while(1);
    return result<0?-13:0;
}
int console_print(const char *text)
{
    if(!console_terminal())return console_physical_print(text);
    while(*text)if(console_putchar((unsigned char)*text++)<0)return -13;
    return 0;
}
void console_puts(const char *text){(void)console_print(text);}
static void terminal_number(unsigned n)
{
    unsigned place=10000U,digit;int started=0;
    if(n>65535U)n=65535U;
    do {
        digit=0;while(n>=place){n-=place;++digit;}
        if(digit || started || place==1U){console_putchar('0'+digit);started=1;}
        /* Small unsigned-word divisions compile to the 68000 DIVU instruction. */
        place=(unsigned short)place/10U;
    }while(place);
}
static void terminal_locate(unsigned x,unsigned y)
{
    console_puts("\033[");terminal_number(y+1U);console_putchar(';');
    terminal_number(x+1U);console_putchar('H');
}
int console_control_iocs(unsigned call,unsigned first,unsigned second,const char *text)
{
    if(!console_terminal())return console_physical_control_iocs(call,first,second,text);
    if(call==0x20)return console_putchar(first);
    if(call==0x21)return console_print(text);
    if(call==0x23){terminal_locate(first,second);return 0;}
    if(call==0xae || call==0xaf){console_puts(call==0xae?"\033[?25h":"\033[?25l");return 0;}
    /* Geometry/cursor queries, global screen modes and FEP are not virtualized. */
    return -1;
}
void console_putmes(unsigned attribute,unsigned x,unsigned y,unsigned width,const char *text)
{
    if(!console_terminal()){console_physical_putmes(attribute,x,y,width,text);return;}
    terminal_locate(x,y);
    do{if(!*text || console_putchar((unsigned char)*text++)<0)break;}while(width--);
}
unsigned console_region_size(void)
{return console_terminal()?0:console_physical_region_size();}
#endif
static int console_fep_attached(void){return fep_bridge_attached?fep_bridge_attached():0;}
static int console_fep_pop(unsigned owner){return fep_bridge_pop?fep_bridge_pop(owner):-1;}
static int console_fep_space(unsigned owner){return fep_bridge_space?fep_bridge_space(owner):1;}
static int console_fep_push(unsigned owner,unsigned raw,unsigned modifiers)
{return fep_bridge_push?fep_bridge_push(owner,raw,modifiers):0;}
static unsigned char function_key_definitions[712];
static struct function_queue function_input;
static int key_lookahead_valid,key_lookahead;
static unsigned function_mode, function_columns=96;
/* Public BREAKCK is global across EXEC and process exit. Invalid setting
 * words leave it unchanged; only the -1 query result is a defined D0 ABI. */
static unsigned break_setting;
unsigned dos_break_mode(void) { return break_setting; }
int dos_breakck(unsigned requested)
{
    requested &= 65535U;
    if (requested < 3U) break_setting = requested;
    return (int)break_setting;
}

/* B_PUTMES stops at NUL; an empty string is not a request to erase a span. */
static void row_putmes(unsigned attribute,unsigned x,unsigned y,unsigned count,const char *text)
{
    char blank[129];unsigned i;
    if(!text[0] && count<128){
        for(i=0;i<=count;++i)blank[i]=' ';
        blank[i]=0;text=blank;
    }
    console_putmes(attribute,x,y,count,text);
}
static void function_row_redraw(void)
{
    function_row_draw(function_mode,function_columns,function_key_definitions,row_putmes);
}

/* Public IOCS TEXTGET/TEXTPUT bitmaps, not a private OS work-area layout.
 * Save the two console planes separately with explicit TCOLOR selection.
 * Opening the mode window saves the entire row, including input space. */
struct hendsp_row_bitmap { unsigned short width,height;unsigned char data[2048]; };
static struct hendsp_state conversion_row;
static struct hendsp_row_bitmap conversion_mode[2];
static struct hendsp_row_bitmap conversion_candidate[2];
static void conversion_get(void *buffer,unsigned x,unsigned width)
{
    unsigned short *header=(unsigned short *)buffer;
    header[0]=(unsigned short)(width*8);header[1]=16;
    console_control_iocs(0x1a,x*8,496,(const char *)buffer);
}
static void conversion_put(const void *buffer,unsigned x)
{ console_control_iocs(0x1b,x*8,496,(const char *)buffer); }
static void conversion_save(unsigned slot,unsigned x,unsigned width)
{
    unsigned plane;
    for(plane=0;plane<2;++plane){
        console_control_iocs(0x15,1U<<plane,0,0);
        conversion_get(slot==0?conversion_mode+plane:conversion_candidate+plane,x,width);
    }
    console_control_iocs(0x15,0,0,0);
}
static void conversion_restore(unsigned slot,unsigned x,unsigned width)
{
    /* Clear old conversion text before restoring the saved raster. */
    if(width)row_putmes(3,x,31,width-1,"");
    for(unsigned plane=0;plane<2;++plane){
        console_control_iocs(0x15,1U<<plane,0,0);
        conversion_put(slot==0?conversion_mode+plane:conversion_candidate+plane,x);
    }
    console_control_iocs(0x15,0,0,0);
}
static void conversion_text(unsigned attribute,unsigned x,unsigned width,const char *text)
{ if(width) row_putmes(attribute,x,31,width-1,text); }
static unsigned conversion_key_limit;
static void conversion_key_put(unsigned attribute,unsigned x,unsigned y,unsigned width_minus_one,const char *text)
{
    unsigned width=width_minus_one+1;
    if(x>=conversion_key_limit) return;
    if(width>conversion_key_limit-x) width=conversion_key_limit-x;
    row_putmes(attribute,x,y,width-1,text);
}
static void conversion_function_keys(unsigned width)
{
    conversion_key_limit=width;
    function_row_draw(function_mode,function_columns,function_key_definitions,conversion_key_put);
}
static const struct hendsp_ops conversion_ops={conversion_save,conversion_restore,
    conversion_text,conversion_function_keys};
int console_hendsp_control(unsigned mode,unsigned position,const unsigned char *text,unsigned process)
{
    if(console_terminal())return -1;
    return hendsp_control(&conversion_row,mode,position,text,process,
        function_columns,&conversion_ops);
}
void console_hendsp_finish(unsigned process,int keep)
{ if(!console_terminal())hendsp_finish(&conversion_row,process,keep,&conversion_ops); }
static int console_read_key(int blocking);
int dos_fnckey(unsigned mode, unsigned char *buffer)
{
    int result;
    if(console_terminal())return -1;
    result=function_keys_transfer(mode, buffer, function_key_definitions);
    if(!result && ((mode>>8)&255U)==1 && function_mode<2)function_row_redraw();
    return result;
}

int dos_console_fgetc(void)
{
    int character;
    /* IOCS modifier/scan-only events have no character byte. Human68k CON
       FGETC skips these before returning Ctrl-C as data (not a break). */
    do { character = console_read_raw(); } while (!character);
    return character;
}

/* Public READ on CON output endpoints is byte-oriented and does not echo,
   edit BS/CR or route Ctrl-C through the process cancellation vector. */
int dos_console_read_raw(unsigned char *buffer, unsigned count)
{
    unsigned i;
    if (count > 0x7fffffffU) return -12;
    for (i = 0; i < count; ++i) {
        int c=dos_console_fgetc();if(c<0)return i?(int)i:c;buffer[i]=(unsigned char)c;
    }
    return (int)count;
}

void console_read_reset(struct console_read_state *state)
{
    state->position = state->length = 0;
}
void console_flush_input(struct console_read_state *state)
{
    console_read_reset(state);
    if(console_terminal()){terminal_bridge_flush(console_process());return;}
    function_queue_clear(&function_input);
    key_lookahead_valid=0;
    if(fep_bridge_flush)fep_bridge_flush(console_process());
    while (console_peekkey()) (void)console_getkey();
}

int dos_console_read(struct console_read_state *state, unsigned char *buffer, unsigned count)
{
    unsigned i, available;
    if (!count) return 0;
    if (count > 0x7fffffffU) return -12;
    if (state->length > 257 || state->position > state->length) return -13;
    if (state->position == state->length) {
        int length=console_read_line((char *)state->line,255,CONSOLE_LINE_READ);
        unsigned n;
        if(length<0)return length;
        n=(unsigned)length;
        state->line[n++] = '\r';
        state->line[n++] = '\n';
        state->position = 0; state->length = (unsigned short)n;
        console_puts("\r\n");
    }
    available = state->length - state->position;
    if (count > available) count = available;
    for (i = 0; i < count; ++i) buffer[i] = state->line[state->position + i];
    state->position += count;
    if (state->position == state->length) console_read_reset(state);
    return (int)count;
}

int dos_console_write(const unsigned char *buffer, unsigned count)
{
    unsigned i;
    if (count > 0x7fffffffU) return -12;
    for (i = 0; i < count; ++i) {
        int result=console_putchar(buffer[i]);if(result<0)return i?(int)i:result;
    }
    return (int)count;
}

int console_pending(void)
{
    int c;
    if(console_terminal())return terminal_bridge_peek(console_process())>=0;
    if(!console_fep_attached())return key_lookahead_valid || function_queue_peek(&function_input)>=0 || console_peekkey()!=0;
    c=console_read_key(0);
    if(c<0)return 0;
    key_lookahead=c;key_lookahead_valid=1;return 1;
}

int console_peek_raw(void)
{
    /* Public FE transfers IOCS input into the shared DOS lookahead. */
    return dos_keyctrl(1,0);
}

int console_poll_raw(void)
{
    int c=console_pending() ? console_read_key(0) : -1;
    return c<0 ? 0 : c;
}

int dos_console_keysns(void)
{
    return console_pending() ? -1 : 0;
}

int dos_console_inpout(unsigned int mode)
{
    unsigned character = mode & 255;
    if (character == 0xfe) return console_peek_raw();
    if (character == 0xff) return console_poll_raw();
    console_putchar(character);
    return 0;
}

static int console_read_key(int blocking)
{
    unsigned process=console_process();
    if(console_terminal()) {
        int c;
        do {
            c=terminal_bridge_get(process);
            if(c!=FXT_EMPTY)return c<0?-13:c;
            if(!blocking)return -1;
            if(tasks_terminal_wait)tasks_terminal_wait(1000);else if(tasks_poll_idle)tasks_poll_idle();else return -13;
        }while(1);
    }
    if(console_fep_attached() && input_owner!=process) {
        input_owner=process;key_lookahead_valid=0;function_queue_clear(&function_input);
    }
    for (;;) {
        int c;
        unsigned raw,scan,modifiers;
        if(key_lookahead_valid){key_lookahead_valid=0;return key_lookahead;}
        c=console_fep_pop(process);if(c>=0)return c;
        /* Only console input waiting/polling yields; the bridge itself never
         * invokes user code, file I/O, or a scheduler during publication. */
        if(console_fep_attached() && tasks_poll_idle) {
            tasks_poll_idle();
            c=console_fep_pop(process);if(c>=0)return c;
        }
        if(!console_fep_space(process)) {
            if(!blocking)return -1;
            continue;
        }
        c=function_queue_pop(&function_input);
        if(c>=0)raw=(unsigned)c;
        else {
            if(!console_peekkey()) {
                if(!blocking)return -1;
                if(&tasks_enabled && tasks_enabled && tasks_poll_idle) {
                    tasks_poll_idle();continue;
                }
            }
            raw=(unsigned)console_getkey();scan=(raw>>8)&255U;
            if(!(raw&255U)) {
                unsigned shift=(scan>=0x63&&scan<=0x6c)?(unsigned)console_control_iocs(2,0,0,0):0;
                if(!(console_fep_attached() && fep_toggle_key(raw,shift)) &&
                   function_queue_start(&function_input,raw,shift,function_key_definitions))continue;
            }
        }
        modifiers=console_fep_attached()?(unsigned)console_control_iocs(2,0,0,0):0;
        c=console_fep_push(process,raw,modifiers);
        if(c>0)continue;
        if(c<0)continue; /* Space was reserved above; no yield before publish. */
        return (int)(raw&255U);
    }
}

int console_read_raw(void)
{
    return console_read_key(1);
}

int console_read_echo(void)
{
    int character = console_read_raw();
    if(character>=0)console_putchar((unsigned)character);
    return character;
}

int console_read_line(char *line, unsigned limit, int allow_cancel)
{
    unsigned length = 0;
    line[0] = 0;
    for (;;) {
        unsigned before = length;
        int monitor = allow_cancel == CONSOLE_LINE_SHELL;
        int pending_before = monitor_line_pending(line,length);
        int input=console_read_raw();
        unsigned char key;
        if(input<0)return input;
        key=(unsigned char)input;
        /* Public GETS and CON READ terminate through the process Ctrl-C vector.
           Raw FGETC and shell line cancellation retain separate contracts. */
        if ((allow_cancel == CONSOLE_LINE_GETS || allow_cancel == CONSOLE_LINE_READ) && key == 3) {
            if (break_setting == 2U) {
                /* Unlike GETC, the edited input APIs retain byte03 and echo
                 * its caret notation when BREAKCK disables cancellation. */
                if (length < limit) {
                    line[length++] = 3; line[length] = 0;
                    console_puts("^C");
                }
                continue;
            }
            console_puts("^C\r\n");
            dos_console_break();
        }
        unsigned erased_cells = !monitor && length && line[length-1] == 3 ? 2U : 1U;
        int action;
        if(!monitor && (key==3 || key==27))action=-1;
        else action=monitor_line_edit(line,&length,limit,key);
        if (action == 1 || action == 2) {
            return action == 2 ? -1 : (int)length;
        }
        if (action < 0) continue;
        if (length < before) {
            unsigned cells = pending_before ? 0 : before-length;
            if (!monitor && erased_cells == 2U && cells) ++cells;
            while(cells--) console_puts("\b \b");
        } else if(pending_before && length>before) {
            char pair[3]={line[length-2],line[length-1],0};console_puts(pair);
        } else if(!monitor_line_pending(line,length)) console_putchar(key);
    }
}

int dos_console_gets(unsigned char *buffer)
{
    unsigned limit = buffer[0], i;
    char line[256];
    int length;
    buffer[1] = 0;
    /* Public GETS stages partial input until Return, including capacity zero. */
    length = console_read_line(line, limit, CONSOLE_LINE_GETS);
    if(length<0)return length;
    for (i = 0; i <= (unsigned)length; ++i) buffer[2 + i] = (unsigned char)line[i];
    buffer[1] = (unsigned char)length;
    /* Observed short ASCII lines return to column zero without line feed. */
    console_puts("\r");
    return length;
}

unsigned console_function_mode(void){return function_mode;}
void console_function_screen(unsigned columns)
{
    if(console_terminal())return;
    function_columns=columns;
    if(function_mode<3)function_row_redraw();
}
int console_function_control(unsigned requested)
{
    unsigned previous=function_mode,size;
    if(console_terminal())return -1;
    requested&=65535U;
    if(requested>3 || (requested==3&&previous==3))return (int)previous;
    function_mode=requested;
    function_row_redraw();
    size=console_region_size();
    if((previous==3)!=(requested==3) || (size&65535U)!=(requested==3?31U:30U))
        console_control_iocs(0x2e,0,(size&0xffff0000U)|(requested==3?31U:30U),0);
    return (int)previous;
}
void console_initialize(void)
{
    unsigned size=console_region_size();
    console_control_iocs(0x2e,0,(size&0xffff0000U)|30U,0);
    console_control_iocs(0x2a,2,0,0);
    function_row_redraw();
}

int dos_keyctrl(unsigned mode,unsigned argument)
{
    if(console_terminal()) {
        int c;if(!mode)return console_read_raw();
        if(mode!=1)return -1;
        c=terminal_bridge_peek(console_process());return c>=0?c:0;
    }
    if(mode==0)return console_read_raw();
    if(mode==1){
        if(key_lookahead_valid){
            /* A real zero remains consumable while no later input exists.
             * New pending input advances zero; ordinary characters stay FIFO. */
            if(key_lookahead || (function_queue_peek(&function_input)<0 &&
                                !console_peekkey() && !console_fep_attached()))return key_lookahead;
            key_lookahead_valid=0;
        }
        if(!console_pending())return 0;
        key_lookahead=console_read_key(0);key_lookahead_valid=key_lookahead>=0;
        return key_lookahead_valid ? key_lookahead : 0;
    }
    return keyboard_control_status(mode,argument,console_control_iocs);
}
