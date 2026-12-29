/* SPDX-License-Identifier: MIT */
#include "scsi_block.h"
static uint32_t be32(const unsigned char *p)
{return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
int scsi_iocs_rom_available(uint32_t vector)
{
 uint32_t address=vector&0xffffffU;
 return !(address&1)&&((address>=0xea0000U&&address<0xea2000U)||
     (address>=0xfc0000U&&address<0xfc2000U));
}
int scsi_block_probe(struct scsi_block *s,scsi_iocs_fn call,void *context,unsigned target)
{
 union {uint32_t align;unsigned char bytes[8];} capacity={0};
 if(!s)return STORAGE_INVALID;
 *s=(struct scsi_block){0};
 if(!call||target>6)return STORAGE_INVALID;
 s->call=call;s->context=context;s->target=target;
 s->last_error=call(context,SCSI_IOCS_TESTUNIT,target,0,0,0,0);
 if(s->last_error)return STORAGE_NOT_READY;
 s->last_error=call(context,SCSI_IOCS_READCAP,target,0,0,0,capacity.bytes);
 if(s->last_error)return STORAGE_IO;
 {uint32_t last=be32(capacity.bytes),size=be32(capacity.bytes+4);
  if(last==UINT32_MAX)return STORAGE_UNSUPPORTED;
  if(size==256)s->size_code=0;else if(size==512)s->size_code=1;
  else if(size==1024)s->size_code=2;else return STORAGE_UNSUPPORTED;
  s->sectors=last+1;s->sector_bytes=size;
 }
 s->ready=1;return STORAGE_OK;
}
int scsi_block_read(void *context,uint32_t lba,uint32_t count,unsigned char *out,uint32_t *done)
{
 struct scsi_block *s=context;
 if(!done)return STORAGE_INVALID;
 *done=0;
 if(!s||!s->ready||!s->call)return STORAGE_NOT_READY;
 if(lba>s->sectors||count>s->sectors-lba||(!out&&count))return STORAGE_INVALID;
 if(count&&((uintptr_t)out&1U))return STORAGE_INVALID;
 if(lba>0x200000U||count>0x200000U-lba)return STORAGE_UNSUPPORTED;
 if(count>UINT32_MAX/s->sector_bytes)return STORAGE_INVALID;
 while(*done<count){
  uint32_t n=count-*done;if(n>255)n=255;
  s->last_error=s->call(s->context,SCSI_IOCS_READ,s->target,lba+*done,n,s->size_code,out+*done*s->sector_bytes);
  if(s->last_error)return STORAGE_IO;
  *done+=n;
 }
 return STORAGE_OK;
}
int scsi_block_bind(struct scsi_block *s,struct storage_block_device *out)
{
 if(!out)return STORAGE_INVALID;
 *out=(struct storage_block_device){0};
 if(!s||!s->ready)return STORAGE_NOT_READY;
 *out=(struct storage_block_device){s,scsi_block_read,s->sectors,s->sector_bytes,255};return STORAGE_OK;
}
