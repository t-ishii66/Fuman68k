/* SPDX-License-Identifier: MIT */
#include "boot_hdd_core.h"
extern int scsi_request(unsigned,unsigned,unsigned,void *);
int boot_hdd_active(void)
{return *(volatile const unsigned short *)0x3000==FUMAN_HDD_HANDOFF;}
int boot_hdd_read(unsigned long lba,unsigned long count,unsigned char *out)
{return boot_hdd_transfer(lba,count,out,0,scsi_request);}
int boot_hdd_write(unsigned long lba,unsigned long count,const unsigned char *in)
{return boot_hdd_transfer(lba,count,(void *)in,1,scsi_request);}
int boot_hdd_status(void)
{return scsi_request(0x24,0,0,0)?DISK_WRITE_IO:0;}
