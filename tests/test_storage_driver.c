/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../userland/storage-driver/profile.h"
int main(void)
{
 unsigned args[3];unsigned char boot[1024]={0},bpb[12];
 assert(!storage_driver_args((const unsigned char *)"SCSIDRV.X\0" "2\0" "64\0" "1232\0",args));
 assert(args[0]==2&&args[1]==64&&args[2]==1232);
 assert(storage_driver_args((const unsigned char *)"X\0" "7\0" "64\0" "1232\0",args));
 assert(storage_driver_args((const unsigned char *)"X\0" "2\0" "4294967296\0" "1232\0",args));
 assert(storage_driver_args((const unsigned char *)"X\0" "2\0" "64\0" "1232\0" "extra\0",args));
 assert(storage_driver_args((const unsigned char *)"X\0" "2\0" "64\0" "0\0",args));
 assert(storage_driver_range(64,1232,8192,1231,1));
 assert(!storage_driver_range(64,1232,8192,1231,2));
 assert(!storage_driver_range(0xfffffff0U,1232,8192,0,1));
 assert(!storage_driver_range(64,1232,2527,0,1));
 boot[12]=4;boot[13]=1;boot[14]=1;boot[16]=2;boot[17]=192;
 boot[19]=0xd0;boot[20]=4;boot[21]=0xfe;boot[22]=2;
 assert(!storage_driver_bpb(boot,1232,bpb));
 assert(bpb[0]==4&&bpb[1]==0&&bpb[8]==4&&bpb[9]==0xd0);
 boot[13]=2;assert(storage_driver_bpb(boot,1232,bpb));boot[13]=1;
 boot[22]=3;assert(storage_driver_bpb(boot,1232,bpb));boot[22]=2;
 boot[22]=1;assert(storage_driver_bpb(boot,1232,bpb));boot[22]=2;
 assert(storage_driver_bpb(boot,1231,bpb));
 puts("PASS storage DEVICE: bounded arguments, slice bounds, admitted BPB and rejected layouts");return 0;
}
