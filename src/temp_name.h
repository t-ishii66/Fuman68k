/* Independent bounded caller-buffer conversion and decimal carry for MAKETMP. */
#ifndef FUMAN_TEMP_NAME_H
#define FUMAN_TEMP_NAME_H
#include "human_name.h"
#define TEMP_NAME_BYTES 256U
static inline int temporary_name_prepare(char *name,unsigned *length,unsigned *leaf)
{
    unsigned n,i,start=0;
    if(!name) return -13;
    for(n=0;n<TEMP_NAME_BYTES && name[n];++n) {}
    if(n==TEMP_NAME_BYTES) return -13;
    if(n>=2U && name[1]==':') start=2;
    for(i=0;i<n;++i) {
        if(human_name_lead((unsigned char)name[i]) && i+1U<n) ++i;
        else if(name[i]=='\\') start=i+1U;
    }
    for(i=start;i<n;++i) {
        if(human_name_lead((unsigned char)name[i]) && i+1U<n) ++i;
        else if(name[i]=='?') name[i]='0';
    }
    *length=n;*leaf=start;return 0;
}
static inline int temporary_name_advance(char *name,unsigned length,unsigned leaf)
{
    unsigned char digits[TEMP_NAME_BYTES];
    unsigned i,count=0;
    if(length>=TEMP_NAME_BYTES || leaf>length) return 0;
    for(i=leaf;i<length;++i) {
        if(human_name_lead((unsigned char)name[i]) && i+1U<length) ++i;
        else if(name[i]>='0' && name[i]<='9') digits[count++]=(unsigned char)i;
    }
    while(count) {
        i=digits[--count];
        if(name[i]!='9') {++name[i];return 1;}
        name[i]='0';
    }
    return 0; /* overflow leaves zero digits; never retries the wrapped name */
}
#endif
