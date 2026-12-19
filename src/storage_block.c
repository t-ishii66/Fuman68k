/* SPDX-License-Identifier: MIT */
#include "storage_block.h"
#include <stddef.h>
int storage_block_read(const struct storage_block_device *device,uint32_t lba,uint32_t count,
    void *buffer,uint32_t buffer_bytes,uint32_t *completed)
{
 struct storage_block_device d;uint32_t total=0,bytes;unsigned char *out=buffer;
 if(!completed)return STORAGE_INVALID;
 *completed=0;
 if(!device)return STORAGE_INVALID;
 d=*device;
 if(!d.read||!d.sectors||!d.max_blocks||d.sector_bytes<256||d.sector_bytes>4096||
    (d.sector_bytes&(d.sector_bytes-1))||lba>d.sectors||count>d.sectors-lba)
  return STORAGE_INVALID;
 if(!count)return STORAGE_OK;
 if(!buffer||count>UINT32_MAX/d.sector_bytes)return STORAGE_INVALID;
 bytes=count*d.sector_bytes;
 if(bytes>buffer_bytes||(uintptr_t)buffer>UINTPTR_MAX-bytes)return STORAGE_INVALID;
 while(total<count){
  uint32_t n=count-total,got=0;int status;
  if(n>d.max_blocks)n=d.max_blocks;
  status=d.read(d.context,lba+total,n,out+total*d.sector_bytes,&got);
  if(got>n||status>0)return STORAGE_PROTOCOL;
  total+=got;*completed=total;
  if(status)return status;
  if(got!=n)return STORAGE_SHORT;
 }
 return STORAGE_OK;
}
