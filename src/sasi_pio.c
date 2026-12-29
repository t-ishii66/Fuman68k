/* SPDX-License-Identifier: MIT */
#include "sasi_pio.h"

/* Independent state machine; no ROM, emulator or published listing copied.
 * Inside X68000 PDF442-443 (printed438-439): DATA auto-handshakes, STATUS REQ/BSY/IO/CD/MSG
 * bits 0..4; SELECT asserts a target mask, writing STATUS releases selection.
 * READ(6) protocol only; no command capable of changing media is emitted. */
#define REQ 1U
#define BSY 2U
#define IO 4U
#define CD 8U
#define MSG 16U
#define PHASE (IO|CD|MSG)
static unsigned status(struct sasi_pio *c)
{return c->io.read8(c->io.opaque,SASI_PIO_STATUS);}
static void release(struct sasi_pio *c)
{c->io.write8(c->io.opaque,SASI_PIO_STATUS,0);}
static int wait_free(struct sasi_pio *c)
{
    unsigned long n;
    for(n=0;n<c->io.poll_limit;++n)if(!(status(c)&BSY))return 0;
    return SASI_PIO_TIMEOUT;
}
static int wait_selected(struct sasi_pio *c)
{
    unsigned long n;
    for(n=0;n<c->io.poll_limit;++n)if(status(c)&BSY)return 0;
    return SASI_PIO_TIMEOUT;
}
static int ready(struct sasi_pio *c,unsigned phase)
{
    unsigned long n;
    for(n=0;n<c->io.poll_limit;++n){
        unsigned s=status(c);
        if(!(s&BSY))return SASI_PIO_PHASE;
        if(s&REQ)return (s&PHASE)==phase?0:SASI_PIO_PHASE;
    }
    return SASI_PIO_TIMEOUT;
}
static int read_command(struct sasi_pio *c,uint32_t lba,unsigned count,
                        unsigned char *out,uint32_t *done)
{
    unsigned char command[6],result,message;
    unsigned i,j;
    int error=wait_free(c);
    if(error)return error;
    c->io.write8(c->io.opaque,SASI_PIO_SELECT,(unsigned char)(1U<<c->target));
    error=wait_selected(c);
    release(c);
    if(error)return error;
    command[0]=0x08;command[1]=(unsigned char)((lba>>16)&31);
    command[2]=(unsigned char)(lba>>8);command[3]=(unsigned char)lba;
    command[4]=(unsigned char)count;command[5]=0;
    for(i=0;i<6;++i){
        error=ready(c,CD);if(error)return error;
        c->io.write8(c->io.opaque,SASI_PIO_DATA,command[i]);
    }
    for(i=0;i<count;++i){
        for(j=0;j<c->sector_bytes;++j){
            error=ready(c,IO);if(error)return error;
            *out++=c->io.read8(c->io.opaque,SASI_PIO_DATA);
        }
        ++*done;
    }
    error=ready(c,IO|CD);if(error)return error;
    result=c->io.read8(c->io.opaque,SASI_PIO_DATA);
    error=ready(c,IO|CD|MSG);if(error)return error;
    message=c->io.read8(c->io.opaque,SASI_PIO_DATA);
    error=wait_free(c);if(error)return error;
    if(result)return SASI_PIO_STATUS_ERROR;
    if(message)return SASI_PIO_MESSAGE_ERROR;
    return 0;
}
int sasi_pio_read(struct sasi_pio *c,uint32_t lba,uint32_t count,
                  unsigned char *out,uint32_t *done)
{
    int error;
    if(!done)return SASI_PIO_INVALID;
    *done=0;
    if(!c||!c->io.read8||!c->io.write8||!c->io.poll_limit||
       c->target>7||c->lun||
       (c->sector_bytes!=256&&c->sector_bytes!=512&&c->sector_bytes!=1024)||
       lba>c->capacity_sectors||count>c->capacity_sectors-lba||
       lba>0x200000UL||count>0x200000UL-lba||
       count>UINT32_MAX/c->sector_bytes||(!out&&count))return SASI_PIO_INVALID;
    while(count){
        unsigned n=count>256?256:(unsigned)count;
        error=read_command(c,lba,n,out,done);
        if(error){release(c);return error;}
        lba+=n;count-=n;out+=(unsigned long)n*c->sector_bytes;
    }
    return 0;
}
