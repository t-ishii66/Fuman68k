/* Independently initialized public PSPSET body, excluding its memory header. */
#ifndef FUMAN_PROCESS_PSP_H
#define FUMAN_PROCESS_PSP_H
static unsigned process_psp_read(const unsigned char *p)
{ return ((unsigned)p[0]<<24)|((unsigned)p[1]<<16)|((unsigned)p[2]<<8)|p[3]; }
static void process_psp_write(unsigned char *p,unsigned v)
{ p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v; }
static void process_psp_initialize(unsigned char body[240],
    const unsigned char parent[256],unsigned body_address,unsigned return_pc,
    unsigned argument_sp,unsigned caller_ssp,unsigned short sr)
{
    unsigned env=process_psp_read(parent+0x10);
    unsigned cancel=process_psp_read(parent+0x18),error=process_psp_read(parent+0x1c);
    unsigned char inherited[32];unsigned i;
    /* Snapshot before writing: reselecting this same PSP is a valid operation. */
    for(i=0;i<32;++i)inherited[i]=parent[0x40+i];
    process_psp_write(body,env);process_psp_write(body+4,return_pc);
    process_psp_write(body+8,cancel);process_psp_write(body+12,error);
    for(i=0x10;i<0x20;++i)body[i]=0; /* command and new handle bitmap */
    for(i=0x20;i<0x2c;i+=4)process_psp_write(body+i,body_address+240);
    process_psp_write(body+0x2c,argument_sp);
    for(i=0;i<32;++i)body[0x30+i]=inherited[i];
    process_psp_write(body+0x30,(sr&0x2000) ? argument_sp : caller_ssp);
    body[0x34]=sr>>8;body[0x35]=sr;
    body[0x36]=(sr>>8)&0xdf;body[0x37]=sr&0xe0;
    process_psp_write(body+0x50,0); /* process flag */
    process_psp_write(body+0x58,0); /* observed public reserved long at PSP+$68 */
    /* Remaining reserved/path/name bytes retain caller contents. */
}
#endif
