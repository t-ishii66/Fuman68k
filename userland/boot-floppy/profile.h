/* SPDX-License-Identifier: MIT */
#ifndef FUMAN_BOOT_FLOPPY_PROFILE_H
#define FUMAN_BOOT_FLOPPY_PROFILE_H
#include "block_write_status.h"
/* INIT uses the public marker22 in a26-byte bootstrap buffer. It is not
 * the ordinary request length; treating it as such rejects every INIT. */
static int boot_floppy_request_valid(const unsigned char *r)
{return r && (r[2]==0 ? r[0]==22 : r[0]>=26);}
/* The public write-verify request must perform verification, not just write. */
static int boot_floppy_transfer(unsigned lba,unsigned count,unsigned char *data,unsigned mode,
    int (*status)(unsigned),int (*sector)(unsigned,unsigned,unsigned char *))
{
 if(mode>2||lba>=1232||count>1232-lba||(count&&!data))return DISK_WRITE_INVALID;
 if(!count)return 0;
 int present=status(9);if(!(present&2)||(present&1))return DISK_WRITE_IO;
 for(unsigned i=0;i<count;++i){
  int rc=sector(mode?0x45:0x46,lba+i,data+i*1024);if(rc)return rc;
  if(mode==2){rc=sector(0x41,lba+i,data+i*1024);if(rc)return rc;}
 }return 0;
}
#endif
