/* SPDX-License-Identifier: MIT */
#include "storage_block.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned calls,mode;
static int read_blocks(void *ctx,uint32_t lba,uint32_t n,unsigned char *out,uint32_t *done)
{
 assert(ctx==&calls&&n<=2);++calls;
 *done=n;
 if(mode==1&&calls==2){*done=1;return STORAGE_IO;}
 if(mode==2){*done=n-1;return 0;}
 if(mode==3){*done=n+1;return 0;}
 if(mode==4)return 1;
 for(uint32_t i=0;i<n;++i)memset(out+i*512,(int)(lba+i),512);
 return 0;
}
int main(void)
{
 struct storage_block_device d={&calls,read_blocks,100,512,2};unsigned char out[5*512];uint32_t done;
 assert(!storage_block_read(&d,10,5,out,sizeof out,&done)&&done==5&&calls==3);
 for(unsigned i=0;i<sizeof out;++i)assert(out[i]==10+i/512);
 calls=0;assert(storage_block_read(&d,99,2,out,sizeof out,&done)==STORAGE_INVALID&&!done&&!calls);
 assert(storage_block_read(&d,0,5,out,sizeof out-1,&done)==STORAGE_INVALID&&!calls);
 assert(storage_block_read(&d,0,1,0,sizeof out,&done)==STORAGE_INVALID&&!calls);
 assert(!storage_block_read(&d,100,0,0,0,&done)&&!done&&!calls);
 assert(storage_block_read(&d,101,0,0,0,&done)==STORAGE_INVALID&&!calls);
 d.sectors=UINT32_MAX;assert(storage_block_read(&d,0,UINT32_MAX,out,UINT32_MAX,&done)==STORAGE_INVALID&&!calls);
 d.sectors=100;d.sector_bytes=384;assert(storage_block_read(&d,0,1,out,sizeof out,&done)==STORAGE_INVALID&&!calls);
 d.sector_bytes=512;d.max_blocks=0;assert(storage_block_read(&d,0,1,out,sizeof out,&done)==STORAGE_INVALID&&!calls);d.max_blocks=2;
 mode=1;assert(storage_block_read(&d,0,5,out,sizeof out,&done)==STORAGE_IO&&done==3&&calls==2);
 mode=2;calls=0;assert(storage_block_read(&d,0,2,out,sizeof out,&done)==STORAGE_SHORT&&done==1&&calls==1);
 mode=3;calls=0;assert(storage_block_read(&d,0,2,out,sizeof out,&done)==STORAGE_PROTOCOL&&!done);
 mode=4;calls=0;assert(storage_block_read(&d,0,2,out,sizeof out,&done)==STORAGE_PROTOCOL&&!done);
 puts("PASS storage block: bounded chunks, whole-range/overflow checks, zero I/O on reject, partial completion and protocol errors");return 0;
}
