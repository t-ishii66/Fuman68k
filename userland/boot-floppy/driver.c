/* SPDX-License-Identifier: MIT
 * Independent FD1 DEVICE adapter for the native-HDD profile. DOS uses C:;
 * physical IOCS FD0/FD1 numbering is never changed by the boot loader.
 */
#include "block_write_status.h"
#include "profile.h"
extern unsigned char _end[];
static unsigned char bpb[12]={4,0,1,2,0,1,0,192,4,208,254,2};
static unsigned char *const table[]={bpb};
static unsigned get32(const unsigned char *p){return (unsigned)p[0]<<24|(unsigned)p[1]<<16|(unsigned)p[2]<<8|p[3];}
static void put32(unsigned char *p,unsigned n){p[0]=n>>24;p[1]=n>>16;p[2]=n>>8;p[3]=n;}
static int fd_status(unsigned mode)
{
 register unsigned d0 __asm__("d0")=0x4e,d1 __asm__("d1")=0x9100,d2 __asm__("d2")=mode;
 __asm__ volatile("trap #15":"+d"(d0),"+d"(d1),"+d"(d2)::"cc","memory");return d0&255;
}
static int fd_sector(unsigned command,unsigned at,unsigned char *p)
{
 register unsigned d0 __asm__("d0")=command,d1 __asm__("d1")=0x9170;
 register unsigned d2 __asm__("d2")=0x03000000|((at>>4)<<16)|(((at>>3)&1)<<8)|((at&7)+1),d3 __asm__("d3")=1024;
 register unsigned char *a1 __asm__("a1")=p;
 __asm__ volatile("trap #15":"+d"(d0),"+d"(d1),"+d"(d2),"+d"(d3),"+a"(a1)::"cc","memory");
 if(command==0x41){if(d0==0xffffffffU)return DISK_WRITE_INVALID;d0&=~0x800U;}
 return disk_write_status(d0);
}
unsigned storage_driver_request(unsigned char *r)
{
 unsigned error=0,cmd=r[2];
 if(!boot_floppy_request_valid(r))error=3;
 else if(cmd==0){r[13]=1;put32(r+14,(unsigned)_end);put32(r+18,(unsigned)table);}
 else if(r[1])error=1;
 else if(cmd==1)r[14]=(unsigned char)(((fd_status(9)&3)==2 && fd_status(8)==1)?1:255);
 else if(cmd==5&&r[13]==0)r[13]=(unsigned char)fd_status(0);
 else if(cmd==4||cmd==8||cmd==9){
  unsigned address=get32(r+14),count=get32(r+18),lba=get32(r+22);
  if(lba>=1232||count>1232-lba||(count&&(!address||(address&1)||count>(0xffffffffU-address)/1024)))error=8;
  else if(count){int status=boot_floppy_transfer(lba,count,(unsigned char *)address,cmd==9?2:cmd==8?1:0,fd_status,fd_sector);if(status)error=status==DISK_WRITE_PROTECTED?0:11;if(status==DISK_WRITE_PROTECTED){r[3]=0;r[4]=0x10;return 0x1000;}}
 }else error=3;
 if(error)error|=0x1000;
 r[3]=(unsigned char)error;r[4]=(unsigned char)(error>>8);return error;
}
