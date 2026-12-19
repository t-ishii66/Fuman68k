/* SPDX-License-Identifier: MIT. Original deterministic SPC byte-bus model. */
#include "scsi_spc_pio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
struct model {
 unsigned selected,ack,cmd,data,expected,status,message,reads,writes,select_timeout,stuck,free_stuck,status_byte,message_byte;
 unsigned char cdb[10];
};
static unsigned phase(struct model *m)
{return m->cmd<10?2:m->data<m->expected?1:m->status==0?3:7;}
static unsigned char read8(void *opaque,unsigned long address)
{
 struct model *m=opaque;unsigned reg=(unsigned)(address-0xe96020UL);++m->reads;
 switch(reg){
 case 11:
  if(!m->selected)return 0;
  if(m->message){if(m->free_stuck)return 8;m->selected=0;return 0;}
  return (unsigned char)(8|phase(m)|((!m->ack||m->stuck)?128:0));
 case 13:return m->selected?0x80:0;
 case 9:return m->select_timeout?4:16;
 case 23:
  assert(m->ack&&!m->stuck); /* TEMP only after ACK/REQ-low, before ResetACK. */
  if(phase(m)==1){
   if(m->cdb[0]==0x25){static const unsigned char cap[8]={0,0,0,63,0,0,2,0};return cap[m->data];}
   return (unsigned char)m->data;
  }
  return (unsigned char)(phase(m)==3?m->status_byte:m->message_byte);
 default:assert(0);return 0;
 }
}
static void write8(void *opaque,unsigned long address,unsigned char value)
{
 struct model *m=opaque;unsigned reg=(unsigned)(address-0xe96020UL);++m->writes;
 assert(reg!=21); /* DREG forbidden: X68000 DTACK wiring. */
 if(reg==5){
  assert(!(value&0x10)); /* No RESET, including recovery. */
  if(value==0x24){m->selected=1;m->cmd=m->data=m->status=m->message=0;return;}
  if(value==0xe4){assert(!m->ack);m->ack=1;return;}
  assert(value==0xc4&&m->ack);m->ack=0;
  if(m->stuck)return;
  if(m->cmd<10){++m->cmd;if(m->cmd==10)m->expected=m->cdb[0]==0x25?8:((unsigned)m->cdb[7]*256+m->cdb[8])*512;}
  else if(m->data<m->expected)++m->data;
  else if(!m->status)m->status=1;else m->message=1;
 }else if(reg==23){if(m->selected&&m->cmd<10)m->cdb[m->cmd]=value;}
 else if(reg==3)assert(value==0x10);
 else if(reg==1)assert(value==7);
 else if(reg==17)assert(!m->selected||value==phase(m));
 else assert(reg==9||reg==25||reg==27||reg==29);
}
static struct scsi_spc_pio context(struct model *m)
{
 struct scsi_spc_pio c={{m,read8,write8,8},0xe96020UL,7,0,512,64};return c;
}
int main(void)
{
 struct model m={0};struct scsi_spc_pio c=context(&m);unsigned char out[1024];uint32_t done=99;
 assert(!scsi_spc_capacity(&c)&&c.capacity_sectors==64&&c.sector_bytes==512);
 memset(&m,0,sizeof m);assert(!scsi_spc_read(&c,3,2,out,&done)&&done==2);
 assert(m.cdb[0]==0x28&&m.cdb[5]==3&&m.cdb[8]==2);
 for(unsigned i=0;i<sizeof out;++i)assert(out[i]==(unsigned char)i);
 memset(&m,0,sizeof m);assert(!scsi_spc_read(&c,0,0,NULL,&done)&&!done&&!m.reads&&!m.writes);
 assert(scsi_spc_read(&c,63,2,out,&done)==SCSI_SPC_INVALID&&!m.reads&&!m.writes);
 c.target=7;assert(scsi_spc_capacity(&c)==SCSI_SPC_INVALID);c.target=0;
 m.select_timeout=1;assert(scsi_spc_read(&c,0,1,out,&done)==SCSI_SPC_TIMEOUT&&!done);
 memset(&m,0,sizeof m);m.stuck=1;assert(scsi_spc_read(&c,0,1,out,&done)==SCSI_SPC_TIMEOUT&&!done&&!m.ack);
 memset(&m,0,sizeof m);m.free_stuck=1;assert(scsi_spc_read(&c,0,1,out,&done)==SCSI_SPC_TIMEOUT&&done==1);
 memset(&m,0,sizeof m);m.status_byte=2;assert(scsi_spc_read(&c,0,1,out,&done)==SCSI_SPC_STATUS&&done==1&&m.message);
 memset(&m,0,sizeof m);m.message_byte=4;assert(scsi_spc_read(&c,0,1,out,&done)==SCSI_SPC_MESSAGE&&done==1);
 puts("PASS SPC TEMP manual handshake, capacity/read10, bounds and finite failures");return 0;
}
