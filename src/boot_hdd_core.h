/* SPDX-License-Identifier: MIT */
#ifndef FUMAN_BOOT_HDD_CORE_H
#define FUMAN_BOOT_HDD_CORE_H
#include "boot_hdd.h"
#include "block_write_status.h"
/* Fixed generated boot volume only. Never infer a target from an arbitrary
 * partition table or a caller's drive letter. Count units here are1024 bytes. */
static inline int boot_hdd_transfer(unsigned long lba,unsigned long count,void *buffer,
    unsigned write,int (*request)(unsigned,unsigned,unsigned,void *))
{
    unsigned long i;
    if(!buffer || !count || count>8 || lba>=FUMAN_HDD_SECTORS || count>FUMAN_HDD_SECTORS-lba || write>1)
        return DISK_WRITE_INVALID;
    if(!write)return request(0x21,FUMAN_HDD_BASE+lba*2,count*2,buffer)?DISK_WRITE_IO:0;
    /* Bound each write failure to one logical sector. Completed prefixes may
     * remain on a later failure, exactly as for the existing boot writer. */
    for(i=0;i<count;++i)if(request(0x22,FUMAN_HDD_BASE+(lba+i)*2,2,(unsigned char *)buffer+i*1024))return DISK_WRITE_IO;
    return 0;
}
#endif
