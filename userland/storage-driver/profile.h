/* SPDX-License-Identifier: MIT */
#ifndef FUMAN_STORAGE_DRIVER_PROFILE_H
#define FUMAN_STORAGE_DRIVER_PROFILE_H
#include <stdint.h>
/* CONFIG INIT supplies a double-NUL token list. Limit reads to 512 bytes. */
static int storage_driver_args(const unsigned char *p,unsigned out[3])
{
 unsigned at=0,i;
 if(!p)return -1;
 while(at<512 && p[at])++at;
 if(at==512)return -1;
 ++at;
 for(i=0;i<3;++i){
  unsigned v=0,n=0;
  while(at<512 && p[at]){
   unsigned c=p[at++];
   if(c<'0'||c>'9'||v>(UINT32_MAX-(c-'0'))/10U)return -1;
   v=v*10+c-'0';++n;
  }
  if(at==512||!n)return -1;
  out[i]=v;++at;
 }
 return at<512&&!p[at]&&out[0]<7&&out[2]&&out[2]<=1232?0:-1;
}
static unsigned storage_le16(const unsigned char *p)
{return p[0]|(unsigned)p[1]<<8;}
/* Initial external-volume profile: FAT12, one 1024-byte sector/cluster. */
static int storage_driver_bpb(const unsigned char *boot,unsigned count,unsigned char bpb[12])
{
 unsigned fat=storage_le16(boot+14),root=storage_le16(boot+17);
 unsigned total=storage_le16(boot+19),spf=storage_le16(boot+22),fats=boot[16];
 if(storage_le16(boot+11)!=1024||boot[13]!=1||total!=count||!total||total>1232||
    !fat||!root||root>192||!spf||spf>2||(fats!=1&&fats!=2)||
    fat+fats*spf+(root*32+1023)/1024>=total||
    total-fat-fats*spf-(root*32+1023)/1024>(spf*1024*2)/3-2||
    1+2*spf+total-fat-fats*spf>1232)return -1;
 bpb[0]=4;bpb[1]=0;bpb[2]=1;bpb[3]=(unsigned char)fats;
 bpb[4]=(unsigned char)(fat>>8);bpb[5]=(unsigned char)fat;
 bpb[6]=(unsigned char)(root>>8);bpb[7]=(unsigned char)root;
 bpb[8]=(unsigned char)(total>>8);bpb[9]=(unsigned char)total;
 bpb[10]=boot[21];bpb[11]=(unsigned char)spf;return 0;
}
static int storage_driver_range(unsigned start,unsigned sectors,unsigned capacity,
                                unsigned lba,unsigned count)
{
 return sectors&&sectors<=1232&&start<capacity&&sectors<=(capacity-start)/2&&
        lba<sectors&&count<=sectors-lba;
}
#endif
