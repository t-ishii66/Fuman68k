/* SPDX-License-Identifier: MIT */
#include "scsi_block.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned calls,reads,mode;static uint32_t last=32767,sector=512;
static void put32(unsigned char *p,uint32_t n){p[0]=n>>24;p[1]=n>>16;p[2]=n>>8;p[3]=n;}
static int invoke(void *context,unsigned op,unsigned target,uint32_t lba,uint32_t count,unsigned size,void *buffer)
{
 assert(context==&calls&&target==5);++calls;
 if(op==SCSI_IOCS_TESTUNIT)return mode==1?-7:0;
 if(op==SCSI_IOCS_READCAP){if(mode==2)return -8;put32(buffer,last);put32((unsigned char *)buffer+4,sector);return 0;}
 assert(op==SCSI_IOCS_READ&&count&&count<=255&&size<=2);
 assert((256U<<size)==sector);++reads;if(mode==3&&reads==2)return -9;
 memset(buffer,(int)(lba&255),count*sector);return 0;
}
int main(void)
{
 struct scsi_block s;struct storage_block_device d;static unsigned char out[257*1024];uint32_t done;
 assert(!scsi_iocs_rom_available(0xf5ff1b1eU)&&!scsi_iocs_rom_available(0)&&!scsi_iocs_rom_available(UINT32_MAX));
 assert(scsi_iocs_rom_available(0xf5ea0020U)&&scsi_iocs_rom_available(0xfc0010U));
 assert(!scsi_iocs_rom_available(0xea0021U)&&!scsi_iocs_rom_available(0xfc2000U)&&!scsi_iocs_rom_available(0x80000U));
 assert(!scsi_block_probe(&s,invoke,&calls,5)&&s.ready&&s.sectors==32768&&s.sector_bytes==512&&calls==2);
 assert(!scsi_block_bind(&s,&d)&&d.max_blocks==255);
 {unsigned before=calls;assert(scsi_block_read(&s,0,1,out+1,&done)==STORAGE_INVALID&&!done&&calls==before);}
 assert(!storage_block_read(&d,12,257,out,sizeof out,&done)&&done==257&&reads==2);
 assert(out[0]==12&&out[255*512]==(unsigned char)(12+255));
 mode=3;reads=0;assert(storage_block_read(&d,0,257,out,sizeof out,&done)==STORAGE_IO&&done==255&&s.last_error==-9);
 mode=1;assert(scsi_block_probe(&s,invoke,&calls,5)==STORAGE_NOT_READY&&!s.ready);
 assert(scsi_block_bind(&s,&d)==STORAGE_NOT_READY&&!d.read);
 mode=2;assert(scsi_block_probe(&s,invoke,&calls,5)==STORAGE_IO&&!s.ready);
 mode=0;sector=768;assert(scsi_block_probe(&s,invoke,&calls,5)==STORAGE_UNSUPPORTED);
 sector=512;last=UINT32_MAX;assert(scsi_block_probe(&s,invoke,&calls,5)==STORAGE_UNSUPPORTED);
 last=0x3fffff;assert(!scsi_block_probe(&s,invoke,&calls,5));calls=0;
 assert(scsi_block_read(&s,0x200000,1,out,&done)==STORAGE_UNSUPPORTED&&!done&&!calls);
 assert(!scsi_block_read(&s,0x200000,0,0,&done)&&!calls);
 for(unsigned size=0;size<3;++size){sector=256U<<size;last=32767;
  assert(!scsi_block_probe(&s,invoke,&calls,5)&&s.size_code==size);
  assert(!scsi_block_read(&s,0,1,out,&done)&&done==1);
 }
 calls=0;assert(scsi_block_probe(&s,invoke,&calls,7)==STORAGE_INVALID&&!calls);
 puts("PASS SCSI IOCS block: target routing, capacity/size validation, READ6 splitting and errors; no reset/write calls");return 0;
}
