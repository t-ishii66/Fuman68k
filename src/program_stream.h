/* Independent sequential R/HU loading into caller-owned storage. */
#ifndef FUMAN_PROGRAM_STREAM_H
#define FUMAN_PROGRAM_STREAM_H
#include "program_image.h"
#include "xvalidate.h"
typedef int (*program_stream_read)(void *,unsigned char *,unsigned);
static unsigned long stream_u32(const unsigned char *p)
{ return ((unsigned long)p[0]<<24)|((unsigned long)p[1]<<16)|((unsigned long)p[2]<<8)|p[3]; }
static int stream_exact(program_stream_read read,void *context,unsigned char *p,unsigned count)
{
    int got=read(context,p,count);
    return got<0 ? got : (unsigned)got==count ? 0 : -13;
}
static int program_stream_load_image(program_stream_read read,void *context,
    unsigned long file_size,unsigned char *output,unsigned long capacity,
    unsigned long base,int format,struct x_image *result)
{
    unsigned char header[64],delta_bytes[4];
    unsigned long text,data,bss,reloc,symbols,entry,fix=0,delta,i,value;
    int status;
    if(format==PROGRAM_FORMAT_R) {
        if(!file_size) return -11;
        if(file_size>capacity) return -8;
        status=stream_exact(read,context,output,(unsigned)file_size);
        if(status<0) return status;
        if(result) {result->entry=0;result->bss_start=result->bss_end=file_size;}
        return (int)file_size;
    }
    if(format!=PROGRAM_FORMAT_X || file_size<64) return -11;
    status=stream_exact(read,context,header,64);
    if(status<0) return status;
    if(header[0]!='H' || header[1]!='U') return -11;
    entry=stream_u32(header+8);text=stream_u32(header+12);
    data=stream_u32(header+16);bss=stream_u32(header+20);
    reloc=stream_u32(header+24);symbols=stream_u32(header+28);
    if(!x_sections_valid(file_size,entry,text,data,bss,reloc,symbols,0xffffffffUL)) return -11;
    if(text>capacity || data>capacity-text || bss>capacity-text-data) return -8;
    status=stream_exact(read,context,output,(unsigned)(text+data));
    if(status<0) return status;
    while(reloc) {
        if(reloc<2) return -11;
        status=stream_exact(read,context,delta_bytes,2);
        if(status<0) return status;
        reloc-=2;delta=((unsigned)delta_bytes[0]<<8)|delta_bytes[1];
        if(delta==1) {
            if(reloc<4) return -11;
            status=stream_exact(read,context,delta_bytes,4);
            if(status<0) return status;
            reloc-=4;delta=stream_u32(delta_bytes);
        }
        if(!x_fixup_valid(fix,delta,text+data)) return -11;
        fix+=delta;value=(stream_u32(output+fix)+base)&0xffffffffUL;
        output[fix]=value>>24;output[fix+1]=value>>16;
        output[fix+2]=value>>8;output[fix+3]=value;
    }
    for(i=0;i<bss;++i) output[text+data+i]=0;
    if(result) {result->entry=entry;result->bss_start=text+data;result->bss_end=text+data+bss;}
    return (int)(text+data+bss);
}
static int program_stream_load(program_stream_read read,void *context,
    unsigned long file_size,unsigned char *output,unsigned long capacity,
    unsigned long base,int format)
{
    return program_stream_load_image(read,context,file_size,output,capacity,base,format,0);
}
#endif
