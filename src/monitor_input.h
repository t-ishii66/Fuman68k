/* Original monitor-only byte editor; DOS line input keeps its own contract. */
#ifndef FUMAN_MONITOR_INPUT_H
#define FUMAN_MONITOR_INPUT_H
#include "human_name.h"
static inline int monitor_line_pending(const char *line, unsigned length)
{
    unsigned i=0;
    while(i<length) {
        if(human_name_sjis_lead((unsigned char)line[i])) {
            if(i+1==length) return 1;
            i+=2;
        } else ++i;
    }
    return 0;
}
static inline int monitor_line_edit(char *line, unsigned *length, unsigned limit, unsigned char key)
{
    unsigned i,last=0;
    int pending=monitor_line_pending(line,*length);
    if(key==3 || key==27) {*length=0;line[0]=0;return 2;}
    if(key=='\r' || key=='\n') return pending ? -1 : 1;
    if(key==8 || key==127) {
        if(!*length) return -1;
        for(i=0;i<*length;) {last=i;i+=human_name_sjis_lead((unsigned char)line[i]) && i+1<*length ? 2 : 1;}
        *length=last;line[last]=0;return 0;
    }
    if(*length>=limit) return -1;
    if(pending) {
        if(key<0x40 || key>0xfc || key==0x7f) return -1;
    } else if(human_name_sjis_lead(key)) {
        if(*length+2>limit) return -1;
    } else if(!((key>=32 && key<=126) || (key>=0xa1 && key<=0xdf))) return -1;
    line[(*length)++]=(char)key;line[*length]=0;return 0;
}
#endif
