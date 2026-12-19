/* SPDX-License-Identifier: MIT
 * Own scripted protocol model, not derived from an emulator/ROM implementation. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../src/sasi_pio.h"
struct model {
 unsigned phase,command_bytes,bytes,expected_bytes,commands,selects,releases;
 unsigned status_reads,accesses,limit,sector_bytes,absent,stuck,short_at;
 unsigned bad_phase,status_value,message_value,hold_free,stall_phase;
 unsigned char command[6],counts[4];
 uint32_t expected_lba;
};
/* phases: idle, selected, command, data, status, message, bus-free */
static unsigned char read8(void *p,unsigned long address)
{
 struct model *m=p;assert(++m->accesses<m->limit);
 if(address==SASI_PIO_STATUS){
  ++m->status_reads;
  if(m->phase==0)return m->stuck?2:0;
  if(m->phase==1)return m->absent?0:2;
  if(m->phase==6)return m->hold_free?2:0;
  if(m->stuck||m->phase==m->stall_phase)return 2;
  if(m->bad_phase)return 2|1|16;
  if(m->phase==2)return 2|1|8;
  if(m->phase==3)return 2|1|4;
  if(m->phase==4)return 2|1|4|8;
  return 2|1|4|8|16;
 }
 assert(address==SASI_PIO_DATA);
 if(m->phase==3){
  unsigned char result=(unsigned char)m->bytes;++m->bytes;
  if(m->bytes==m->expected_bytes||(m->short_at&&m->bytes==m->short_at))m->phase=4;
  return result;
 }
 if(m->phase==4){m->phase=5;return (unsigned char)m->status_value;}
 assert(m->phase==5);m->phase=6;return (unsigned char)m->message_value;
}
static void write8(void *p,unsigned long address,unsigned char value)
{
 struct model *m=p;assert(++m->accesses<m->limit);
 if(address==SASI_PIO_SELECT){assert(value==8);assert(m->phase==0||m->phase==6);m->phase=1;++m->selects;return;}
 if(address==SASI_PIO_STATUS){assert(value==0);++m->releases;if(m->phase==1&&!m->absent){m->phase=2;m->command_bytes=0;}return;}
 assert(address==SASI_PIO_DATA&&m->phase==2&&m->command_bytes<6);
 m->command[m->command_bytes++]=value;
 if(m->command_bytes==6){
  assert(m->command[0]==8&&m->command[1]==((m->expected_lba>>16)&31));
  assert(m->command[2]==((m->expected_lba>>8)&255)&&m->command[3]==(m->expected_lba&255));
  assert(m->command[5]==0&&m->commands<4);
  unsigned count=m->command[4]?m->command[4]:256;
  m->counts[m->commands++]=m->command[4];m->expected_lba+=count;
  m->expected_bytes=count*m->sector_bytes;m->bytes=0;m->phase=3;
 }
}
static struct sasi_pio setup(struct model *m,unsigned sector)
{
 memset(m,0,sizeof *m);m->limit=2000000;m->sector_bytes=sector;
 struct sasi_pio c={{m,read8,write8,5},3,0,sector,0x200000};return c;
}
static void success_and_split(void)
{
 struct model m;struct sasi_pio c=setup(&m,256);uint32_t done;
 static unsigned char output[257*256+2];memset(output,0xa5,sizeof output);
 m.expected_lba=0x12345;
 assert(!sasi_pio_read(&c,0x12345,257,output+1,&done));assert(done==257);
 assert(m.commands==2&&m.counts[0]==0&&m.counts[1]==1&&m.selects==2&&m.releases==2);
 assert(output[0]==0xa5&&output[sizeof output-1]==0xa5);
 for(unsigned i=0;i<257*256;++i)assert(output[i+1]==(unsigned char)i);
 for(unsigned sector=512;sector<=1024;sector*=2){
  c=setup(&m,sector);assert(!sasi_pio_read(&c,0,1,output,&done)&&done==1);
 }
 c=setup(&m,256);m.expected_lba=0x1fffff;
 assert(!sasi_pio_read(&c,0x1fffff,1,output,&done)&&done==1);
}
static void validation(void)
{
 struct model m;struct sasi_pio c=setup(&m,256);uint32_t done=99;unsigned char b[256];
 assert(!sasi_pio_read(&c,0,0,NULL,&done)&&done==0&&m.accesses==0);
 assert(sasi_pio_read(&c,0,1,NULL,&done)==SASI_PIO_INVALID);
 assert(sasi_pio_read(&c,0x1fffff,2,b,&done)==SASI_PIO_INVALID);
 c.capacity_sectors=10;assert(sasi_pio_read(&c,9,2,b,&done)==SASI_PIO_INVALID);
 c.target=8;assert(sasi_pio_read(&c,0,1,b,&done)==SASI_PIO_INVALID);c.target=3;
 c.lun=1;assert(sasi_pio_read(&c,0,1,b,&done)==SASI_PIO_INVALID);c.lun=0;
 c.sector_bytes=128;assert(sasi_pio_read(&c,0,1,b,&done)==SASI_PIO_INVALID);
 assert(m.accesses==0&&done==0);
}
static void failures(void)
{
 struct model m;struct sasi_pio c;uint32_t done;unsigned char b[1024];
 c=setup(&m,256);m.absent=1;
 assert(sasi_pio_read(&c,0,1,b,&done)==SASI_PIO_TIMEOUT&&done==0&&m.status_reads==6&&m.releases>=1);
 c=setup(&m,256);m.stuck=1;
 assert(sasi_pio_read(&c,0,1,b,&done)==SASI_PIO_TIMEOUT&&m.selects==0&&m.status_reads==5&&m.releases==1);
 c=setup(&m,256);m.bad_phase=1;
 assert(sasi_pio_read(&c,0,1,b,&done)==SASI_PIO_PHASE&&done==0&&m.releases==2);
 c=setup(&m,256);m.short_at=300;
 assert(sasi_pio_read(&c,0,2,b,&done)==SASI_PIO_PHASE&&done==1);
 c=setup(&m,256);m.status_value=2;
 assert(sasi_pio_read(&c,0,1,b,&done)==SASI_PIO_STATUS_ERROR&&done==1&&m.phase==6);
 c=setup(&m,256);m.message_value=1;
 assert(sasi_pio_read(&c,0,1,b,&done)==SASI_PIO_MESSAGE_ERROR&&done==1);
 for(unsigned phase=2;phase<=5;++phase){
  c=setup(&m,256);m.stall_phase=phase;
  assert(sasi_pio_read(&c,0,1,b,&done)==SASI_PIO_TIMEOUT);
  assert(done==(phase>=4?1U:0U)&&m.releases==2);
 }
 c=setup(&m,256);m.hold_free=1;
 assert(sasi_pio_read(&c,0,1,b,&done)==SASI_PIO_TIMEOUT&&done==1);
}
int main(void){success_and_split();validation();failures();puts("PASS SASI read-only PIO protocol, limits, partial counts and bounded errors");return 0;}
