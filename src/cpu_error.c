/* Independent CPU fault UI over public IOCS console adapters. */
#include "cpu_error.h"
#include "console.h"
#include "layout.h"
#define REJECTED (*(volatile unsigned *)FUMAN_CPU_REJECT)
#define ACTIVE (*(volatile unsigned *)FUMAN_CPU_UI_ACTIVE)
#define PROMPTS (*(volatile unsigned *)FUMAN_CPU_PROMPT)
static void hexadecimal(unsigned value,unsigned digits)
{
    static const char hex[]="0123456789ABCDEF";
    while(digits) { --digits;console_putchar(hex[(value>>(digits*4))&15]); }
}
unsigned cpu_fault_choice(unsigned vector,unsigned sr,unsigned pc)
{
    int key;
    /* Discard pre-dialog keystrokes, including emulator startup dismissal. */
    while(console_peekkey()) (void)console_getkey();
    ACTIVE=1;
    console_print(vector==4 ? "\r\nFuman68k: illegal instruction" :
                             "\r\nFuman68k: division by zero");
    console_print(" PC=");hexadecimal(pc,8);
    console_print(" SR=");hexadecimal(sr,4);
    console_print("\r\n[A]bort > ");
    ++PROMPTS;
    for(;;) {
        key=console_getkey()&255;
        if(key=='A' || key=='a') { ACTIVE=0;console_print("\r\n");return CPU_FAULT_ABORT; }
        ++REJECTED; /* Public ILLEGAL/DIV0 dialogs leave R/I/Return unavailable. */
    }
}
