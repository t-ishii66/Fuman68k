/* SPDX-License-Identifier: MIT */
/* Drive metadata through public DOS calls only. */
#include "common.h"
#include <string.h>
int fbt_drive(int argc,char **argv)
{
 fbt_reset();
 if(argc==2&&(!strcmp(argv[1],"/?")||!strcmp(argv[1],"--help"))){fbt_text("DRIVE\r\nLists drives for which DOS GETDPB succeeds; does not change mappings or probe raw hardware.\r\n");return fbt_flush()<0?1:0;}
 if(argc!=1){fbt_error("drive",NULL,"unexpected argument",0);return 2;}
 int current=_dos_curdrv();unsigned count=0;
 for(unsigned i=0;i<26;++i){struct dos_dpbptr dpb;memset(&dpb,0,sizeof dpb);if(_dos_getdpb((int)i+1,&dpb)<0)continue;
  char name[4]={(char)('A'+i),':',' ',0},number[16];fbt_text(name);fbt_text(current==(int)i?"* ":"  ");
  fbt_decimal(number,dpb.byte,0,' ');fbt_text(number);fbt_text(" bytes/sector, ");fbt_decimal(number,(unsigned)dpb.sec+1,0,' ');fbt_text(number);fbt_text(" sectors/cluster\r\n");++count;
 }
 if(!count)fbt_text("No readable drive metadata\r\n");
 return fbt_flush()<0?1:0;
}
#ifndef FBT_TEST
unsigned int _stack_size=8192;
unsigned int _heap_size=8192;
int main(int argc,char **argv){return fbt_drive(argc,argv);}
#endif
