/* SPDX-License-Identifier: MIT
 * Original read-only CONFIG.SYS DEVICE driver. Explicit partition slice;
 * no autodetection, partition writes, bus reset or write command.
 */
#include "profile.h"
#include "scsi_spc_pio.h"
extern unsigned char _end[];
static struct scsi_spc_pio controller;
static unsigned start_sector,volume_sectors,ready;
static unsigned char bpb[12],boot[1024] __attribute__((aligned(4)));
static unsigned char *const bpb_table[]={bpb};
static unsigned get32(const unsigned char *p)
{return (unsigned)p[0]<<24|(unsigned)p[1]<<16|(unsigned)p[2]<<8|p[3];}
static void put32(unsigned char *p,unsigned n)
{p[0]=(unsigned char)(n>>24);p[1]=(unsigned char)(n>>16);p[2]=(unsigned char)(n>>8);p[3]=(unsigned char)n;}
static unsigned char read8(void *unused,unsigned long address)
{(void)unused;return *(volatile unsigned char *)address;}
static void write8(void *unused,unsigned long address,unsigned char value)
{(void)unused;*(volatile unsigned char *)address=value;}
static int read_volume(unsigned lba,unsigned count,unsigned char *out)
{
 uint32_t done=0;
 if(!storage_driver_range(start_sector,volume_sectors,controller.capacity_sectors,lba,count))return -1;
 if(!count)return 0;
 return scsi_spc_read(&controller,start_sector+lba*2,count*2,out,&done)||done!=count*2?-1:0;
}
unsigned storage_driver_request(unsigned char *r)
{
 unsigned error=0,cmd=r[2];
 if(cmd==0){
  unsigned args[3];ready=0;
  if(storage_driver_args((const unsigned char *)get32(r+18),args))error=3;
  else {
   controller.io.opaque=0;controller.io.read8=read8;controller.io.write8=write8;
   controller.io.poll_limit=100000;controller.base=0xe96020;
   controller.initiator=7;controller.target=args[0];
   start_sector=args[1];volume_sectors=args[2];
   if(scsi_spc_capacity(&controller)||controller.sector_bytes!=512||
      read_volume(0,1,boot)||storage_driver_bpb(boot,volume_sectors,bpb))error=2;
   else {ready=1;r[13]=1;put32(r+18,(unsigned)bpb_table);}
  }
  put32(r+14,(unsigned)_end);
 } else if(!ready||r[1])error=1;
 else if(r[0]<26)error=3;
 else if(cmd==1)r[14]=1; /* Fixed, nonremovable test medium: unchanged. */
 else if(cmd==5&&r[13]==0)r[13]=0;
 else if(cmd==8||cmd==9){
  /* Public write-protect disk error: high byte 0x10, low byte zero. */
  r[3]=0;r[4]=0x10;return 0x1000;
 }
 else if(cmd==4){
  unsigned address=get32(r+14),count=get32(r+18),lba=get32(r+22);
  if(!storage_driver_range(start_sector,volume_sectors,controller.capacity_sectors,lba,count)||
     (count&&(!address||(address&1)||count>(UINT32_MAX-address)/1024)))error=8;
  else if(read_volume(lba,count,(unsigned char *)address))error=11;
 } else error=3;
 if(error)error|=0x1000;
 r[3]=(unsigned char)error;r[4]=(unsigned char)(error>>8);return error;
}
