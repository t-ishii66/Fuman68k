/* Original public PSP filename fields (XC20 manual, printed page655).
 * Canonical path is already validated by the mounted-volume resolver. */
#ifndef FUMAN_PROCESS_NAME_H
#define FUMAN_PROCESS_NAME_H
#include "human_name.h"
#define PROCESS_NAME_INPUT_BYTES 256U
static inline int process_name_set(unsigned char psp[256],
    const char *path, unsigned drive)
{
    unsigned length, leaf=0, i;
    if(drive>=26 || !path[0] || path[0]=='\\') return -13;
    for(length=0;length<PROCESS_NAME_INPUT_BYTES && path[length];++length) {
        if(human_name_lead((unsigned char)path[length])) {
            unsigned char tail;
            if(length+1>=PROCESS_NAME_INPUT_BYTES) return -13;
            tail=(unsigned char)path[length+1];
            if(tail<0x40 || tail>0xfc || tail==0x7f) return -13;
            ++length;
        } else if(path[length]=='\\') leaf=length+1;
    }
    if(length==PROCESS_NAME_INPUT_BYTES || length==leaf || length-leaf>=24 || leaf+2>66) return -13;
    /* Preflight both fields before touching the caller's PSP. */
    psp[0x80]=(unsigned char)('A'+drive);psp[0x81]=':';
    for(i=0;i<66;++i)psp[0x82+i]=0;
    for(i=0;i<24;++i)psp[0xc4+i]=0;
    psp[0x82]='\\';
    for(i=0;i<leaf;++i)psp[0x83+i]=(unsigned char)path[i];
    for(i=leaf;i<length;++i)psp[0xc4+i-leaf]=(unsigned char)path[i];
    return 0;
}
static inline int process_name_set_83(unsigned char psp[256],
    const unsigned char name[11], unsigned drive)
{
    char path[13];unsigned base=8,ext=3,i,n=0;
    while(base && name[base-1]==' ')--base;
    while(ext && name[8+ext-1]==' ')--ext;
    if(!base)return -13;
    for(i=0;i<base;++i)path[n++]=(char)name[i];
    if(ext){path[n++]='.';for(i=0;i<ext;++i)path[n++]=(char)name[8+i];}
    path[n]=0;return process_name_set(psp,path,drive);
}
static inline int process_name_set_entry(unsigned char psp[256],
    const unsigned char entry[32], unsigned drive)
{
    unsigned char logical[HUMAN_NAME_BYTES];char path[23];
    if(!entry[0] || entry[0]==0xe5 || (entry[11]&0x18)) return -13;
    human_name_load(entry,logical);
    if(!human_name_text(logical,path)) return -13;
    return process_name_set(psp,path,drive);
}
#endif
