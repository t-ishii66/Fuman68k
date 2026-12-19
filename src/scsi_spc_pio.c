/* SPDX-License-Identifier: MIT
 * Independently implemented from Fujitsu MB87030 User's Manual May1986,
 * printed21-24(selection),29 Fig4.3.5(manual initiator),35 Fig4.7.1(TEMP).
 * MB89352 asynchronous equivalence: Fujitsu SCSI Product Guide1989 p4.
 * X68000 byte spacing/DTACK: Inside X68000 printed471,477,486.
 * No firmware, emulator implementation or published program listing used.
 */
#include "scsi_spc_pio.h"
#include <stdint.h>
enum { BDID=1,SCTL=3,SCMD=5,INTS=9,PSNS=11,SSTS=13,PCTL=17,
       TEMP=23,TCH=25,TCM=27,TCL=29 };
static unsigned rd(struct scsi_spc_pio *c,unsigned reg)
{return c->io.read8(c->io.opaque,c->base+reg);}
static void wr(struct scsi_spc_pio *c,unsigned reg,unsigned n)
{c->io.write8(c->io.opaque,c->base+reg,(unsigned char)n);}
static int valid(const struct scsi_spc_pio *c)
{return c&&c->io.read8&&c->io.write8&&c->io.poll_limit&&
 c->initiator<8&&c->target<8&&c->initiator!=c->target&&c->base<=~0UL-29;}
static int req(struct scsi_spc_pio *c,unsigned phase)
{
 for(unsigned long n=0;n<c->io.poll_limit;++n){
  unsigned s=rd(c,PSNS);
  if(!(s&8))return SCSI_SPC_PHASE;
  if(s&128)return (s&7)==phase?0:SCSI_SPC_PHASE;
 }
 return SCSI_SPC_TIMEOUT;
}
static int byte(struct scsi_spc_pio *c,unsigned phase,unsigned char *b,int input)
{
 int result=req(c,phase);if(result)return result;
 wr(c,PCTL,phase);
 if(!input)wr(c,TEMP,*b);
 wr(c,SCMD,0xe4); /* Set ACK; Program Transfer suppresses unwanted DREQ. */
 for(unsigned long n=0;n<c->io.poll_limit;++n)if(!(rd(c,PSNS)&128)){
  /* Input TEMP is latched at ACK assertion; read AFTER target lowers REQ. */
  if(input)*b=(unsigned char)rd(c,TEMP);
  wr(c,SCMD,0xc4);return 0;
 }
 /* Drop our ACK, but never assert RESET or pretend the target completed. */
 wr(c,SCMD,0xc4);return SCSI_SPC_TIMEOUT;
}
static int select_target(struct scsi_spc_pio *c)
{
 if((rd(c,PSNS)&0x58)||(rd(c,SSTS)&0xf0))return SCSI_SPC_BUSY;
 wr(c,SCTL,0x10); /* arbitration, normal mode; interrupts/parity disabled */
 wr(c,BDID,c->initiator);wr(c,PCTL,0);wr(c,INTS,255);
 wr(c,TEMP,(1U<<c->initiator)|(1U<<c->target));
 wr(c,TCH,0x27);wr(c,TCM,0x10);wr(c,TCL,3); /* finite chip timeout */
 wr(c,SCMD,0x24);
 for(unsigned long n=0;n<c->io.poll_limit;++n){
  unsigned i=rd(c,INTS);
  if(i&4){wr(c,INTS,4);return SCSI_SPC_TIMEOUT;}
  if(i&0xc3)return SCSI_SPC_PHASE;
  if(i&16){wr(c,INTS,16);return (rd(c,SSTS)&0xc0)==0x80?0:SCSI_SPC_PHASE;}
 }
 /* A software timeout is not a bus abort. Never rewrite a running counter. */
 return SCSI_SPC_TIMEOUT;
}
static int command(struct scsi_spc_pio *c,unsigned char cdb[10],unsigned char *out,
                   uint32_t bytes,uint32_t *received)
{
 unsigned char status=0,message=0;int result=select_target(c);*received=0;
 if(result)return result;
 for(unsigned i=0;i<10;++i){result=byte(c,2,cdb+i,0);if(result)return result;}
 while(*received<bytes){
  result=byte(c,1,out+*received,1);if(result)return result;++*received;
 }
 result=byte(c,3,&status,1);if(result)return result;
 result=byte(c,7,&message,1);if(result)return result;
 for(unsigned long n=0;n<c->io.poll_limit;++n)if(!(rd(c,PSNS)&8))
  return status?SCSI_SPC_STATUS:message?SCSI_SPC_MESSAGE:0;
 return SCSI_SPC_TIMEOUT;
}
static uint32_t be32(const unsigned char *p)
{return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
int scsi_spc_capacity(struct scsi_spc_pio *c)
{
 unsigned char cdb[10]={0x25},data[8];uint32_t got,last,size;int result;
 if(!valid(c))return SCSI_SPC_INVALID;
 result=command(c,cdb,data,8,&got);if(result)return result;
 last=be32(data);size=be32(data+4);
 if(last==UINT32_MAX||(size!=256&&size!=512&&size!=1024))return SCSI_SPC_INVALID;
 c->sector_bytes=(unsigned)size;c->capacity_sectors=last+1;return 0;
}
int scsi_spc_read(struct scsi_spc_pio *c,uint32_t lba,uint32_t count,
                  unsigned char *out,uint32_t *done)
{
 if(!done)return SCSI_SPC_INVALID;
 *done=0;
 if(!valid(c))return SCSI_SPC_INVALID;
 if(!count)return 0;
 if(!out||(c->sector_bytes!=256&&c->sector_bytes!=512&&c->sector_bytes!=1024)||
    lba>=c->capacity_sectors||count>c->capacity_sectors-lba||
    count>UINT32_MAX/c->sector_bytes||
    (uintptr_t)out>UINTPTR_MAX-(count*c->sector_bytes-1))return SCSI_SPC_INVALID;
 while(count){
  uint32_t n=count>65535?65535:count,got=0;unsigned char cdb[10]={0x28};int result;
  cdb[2]=(unsigned char)(lba>>24);cdb[3]=(unsigned char)(lba>>16);
  cdb[4]=(unsigned char)(lba>>8);cdb[5]=(unsigned char)lba;
  cdb[7]=(unsigned char)(n>>8);cdb[8]=(unsigned char)n;
  result=command(c,cdb,out,n*c->sector_bytes,&got);*done+=got/c->sector_bytes;
  if(result)return result;
  out+=n*c->sector_bytes;lba+=n;count-=n;
 }
 return 0;
}
