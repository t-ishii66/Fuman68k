/* SPDX-License-Identifier: MIT
 * Read-only transport check. The attached image must be disposable and
 * explicitly selected. No filesystem, reset, format or write request. */
#include "storage_block.h"
#include "scsi_block.h"
#include "sasi_pio.h"
#include "scsi_spc_pio.h"
#include <x68k/dos.h>
#include <x68k/iocs.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct sasi_pio sasi;
static struct scsi_block scsi;
static struct scsi_spc_pio spc;
static struct storage_block_device device;
static union {uint32_t align;unsigned char bytes[2048];} buffer;
static unsigned char read8(void *unused,unsigned long address)
{(void)unused;return *(volatile unsigned char *)(uintptr_t)address;}
static void write8(void *unused,unsigned long address,unsigned char value)
{(void)unused;*(volatile unsigned char *)(uintptr_t)address=value;}
static int sasi_read(void *context,uint32_t lba,uint32_t count,unsigned char *out,uint32_t *done)
{return sasi_pio_read(context,lba,count,out,done);}
static int spc_read(void *context,uint32_t lba,uint32_t count,unsigned char *out,uint32_t *done)
{return scsi_spc_read(context,lba,count,out,done);}
static int scsi_call(void *unused,unsigned command,unsigned target,uint32_t lba,uint32_t count,unsigned size,void *buffer_ptr)
{
 register unsigned d0 __asm__("d0")=0xf5,d1 __asm__("d1")=command;
 register unsigned d2 __asm__("d2")=lba,d3 __asm__("d3")=count;
 register unsigned d4 __asm__("d4")=target,d5 __asm__("d5")=size;
 register void *a1 __asm__("a1")=buffer_ptr;
 (void)unused;
 __asm__ volatile("trap #15":"+d"(d0),"+d"(d1),"+d"(d2),"+d"(d3),"+d"(d4),"+d"(d5),"+a"(a1)::"a0","cc","memory");
 return (int)d0;
}
static int number(const char *text,uint32_t *out)
{
 uint32_t n=0;if(!text||!*text)return 0;
 for(;*text;++text){unsigned c=(unsigned char)*text;if(c<'0'||c>'9'||n>(UINT32_MAX-(c-'0'))/10)return 0;n=n*10+c-'0';}
 *out=n;return 1;
}
static unsigned char expected(uint32_t lba,uint32_t byte)
{
 static const unsigned char magic[]="FUMANRD1";
 static const unsigned char header[]="X68SCSI1";
 if(!lba){
  if(byte<8)return header[byte];
  if(byte<10)return (unsigned char)(device.sector_bytes>>(8-(byte-8)*8));
  if(byte<14)return (unsigned char)(device.sectors>>(24-(byte-10)*8));
 }
 if(byte<8)return magic[byte];
 if(byte<12)return (unsigned char)(lba>>(24-(byte-8)*8));
 if(byte<14)return (unsigned char)(device.sector_bytes>>(8-(byte-12)*8));
 return (unsigned char)(lba*17U+byte*13U+0x5aU);
}
static int check(uint32_t lba,uint32_t count)
{
 uint32_t done=0;int result;
 memset(buffer.bytes,0,sizeof buffer.bytes);
 result=storage_block_read(&device,lba,count,buffer.bytes,sizeof buffer.bytes,&done);
 printf("Read %lu + %lu: status %d, blocks %lu\r\n",(unsigned long)lba,(unsigned long)count,result,(unsigned long)done);
 if(result||done!=count)return 0;
 for(uint32_t block=0;block<count;++block)for(uint32_t i=0;i<device.sector_bytes;++i)
  if(buffer.bytes[block*device.sector_bytes+i]!=expected(lba+block,i)){
   printf("Fixture mismatch at block %lu byte %lu\r\n",(unsigned long)(lba+block),(unsigned long)i);return 0;
  }
 return 1;
}
int main(int argc,char **argv)
{
 uint32_t target,bytes=0,sectors=0;int old_super,result=1;
 if(argc<3||!number(argv[2],&target)||target>6){
  puts("STORCHK scsi ID | STORCHK scsi-iocs ID | STORCHK sasi ID SECTOR_BYTES SECTORS");return 1;
 }
 if(!strcmp(argv[1],"sasi")){
  if(argc!=5||!number(argv[3],&bytes)||!number(argv[4],&sectors)||
     (bytes!=256&&bytes!=512&&bytes!=1024)||sectors<4||sectors>0x200000U)return 1;
  sasi=(struct sasi_pio){{0,read8,write8,100000},target,0,bytes,sectors};
  device=(struct storage_block_device){&sasi,sasi_read,sectors,bytes,128};
 }else if((strcmp(argv[1],"scsi")&&strcmp(argv[1],"scsi-iocs"))||argc!=3)return 1;
 printf("Fuman storage read-only check: %s ID %lu\r\n",argv[1],(unsigned long)target);
 old_super=_dos_super(0);
 if(!strcmp(argv[1],"scsi")){
  int status;
  spc=(struct scsi_spc_pio){{0,read8,write8,100000},0xe96020UL,7,target,0,0};
  status=scsi_spc_capacity(&spc);
  printf("SCSI direct capacity: %d\r\n",status);
  if(status)goto finish;
  device=(struct storage_block_device){&spc,spc_read,spc.capacity_sectors,spc.sector_bytes,128};
 }else if(!strcmp(argv[1],"scsi-iocs")){
  uint32_t vector=(uint32_t)_iocs_b_lpeek((const void *)0x7d4UL);
  if(!scsi_iocs_rom_available(vector)){
   puts("No recognized SCSI IOCS handler; no SCSI command issued.");goto finish;
  }
  int status=scsi_block_probe(&scsi,scsi_call,0,target);
  printf("SCSI probe: %d, IOCS status %d\r\n",status,scsi.last_error);
  if(status||scsi_block_bind(&scsi,&device))goto finish;
 }
 printf("Geometry: %lu blocks x %lu bytes\r\n",(unsigned long)device.sectors,(unsigned long)device.sector_bytes);
 if(device.sectors<4||!check(0,1)||!check(1,2)||!check(device.sectors/2,1)||!check(device.sectors-1,1))goto finish;
 puts("PASS: fixture bytes match; no disk writes issued");result=0;
finish:
 if(old_super>=0)(void)_dos_super(old_super);
 return result;
}
