/* Original mode-0 program format selection, from public Human68k 3.02 calls. */
#ifndef FUMAN_PROGRAM_IMAGE_H
#define FUMAN_PROGRAM_IMAGE_H
#include "ximage.h"
#include "human_name.h"
#define PROGRAM_FORMAT_R 1
#define PROGRAM_FORMAT_Z 2
#define PROGRAM_FORMAT_X 3
static inline int program_format_from_name(const char *name,unsigned type)
{
    const char *extension=0;
    unsigned i;
    if(!name) return -13;
    for(i=0;i<256 && name[i];++i) {
        unsigned char c=(unsigned char)name[i];
        if(human_name_lead(c)) {
            if(i+1>=256 || !name[i+1]) return -13;
            ++i;
        } else if(c=='\\' || c==':') extension=0;
        else if(c=='.') extension=name+i+1;
    }
    if(i==256) return -13;
    /* In the measured mode-0 calls, a recognized suffix takes priority even
     * when the caller's TYPE byte requests another format. */
    if(extension && extension[0] && !extension[1]) {
        unsigned c=(unsigned char)extension[0];
        if(c>='a' && c<='z') c-=32;
        if(c=='R') return PROGRAM_FORMAT_R;
        if(c=='Z') return PROGRAM_FORMAT_Z;
        if(c=='X') return PROGRAM_FORMAT_X;
    }
    return type>=1 && type<=3 ? (int)type : -13;
}
static inline int program_image_prepare(unsigned char *image,
    unsigned long bytes,unsigned long capacity,unsigned long base,int format,
    struct x_image *result)
{
    if(!image || !result) return -11;
    if(format==PROGRAM_FORMAT_X)
        return x_image_prepare(image,bytes,capacity,base,result);
    if(format!=PROGRAM_FORMAT_R || !bytes || bytes>capacity) return -11;
    /* Raw bytes already occupy their execution address. No HU header,
     * relocation stream, or additional BSS exists in this format. */
    result->entry=0;result->bss_start=result->bss_end=bytes;
    return 0;
}
#endif
