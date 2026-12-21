/* SPDX-License-Identifier: MIT. Original external CAT.X; binary-safe DOS IO. */
#include "common.h"
#include <string.h>
#if !defined(FBT_TEST) && !defined(FBT_LIBRARY)
unsigned int _stack_size=8192;
unsigned int _heap_size=8192;
#endif
int fbt_cat(int argc,char **argv)
{
 char buffer[4096];int first=1,status=0,number=0,start=1;uint32_t line=1;
 fbt_reset();
 for(;first<argc&&argv[first][0]=='-'&&argv[first][1];++first){
  if(!strcmp(argv[first],"--")){++first;break;}
  if(!strcmp(argv[first],"--help")){fbt_text("Usage: cat [-n] [--] [FILE ...]\r\nConcatenate files; '-' or no FILE reads standard input.\r\n");return fbt_flush()<0?1:0;}
  if(strcmp(argv[first],"-n")){fbt_error("cat",argv[first],"unsupported option",0);return 2;}number=1;
 }
 int count=first<argc?argc-first:1;
 for(int i=0;i<count;++i){
  const char *path=first<argc?argv[first+i]:"-";
  int close_file=strcmp(path,"-")!=0;
  int fd=close_file?_dos_open(path,0):0;
  if(fd<0){fbt_error("cat",path,"cannot open",fd);status=1;continue;}
  for(;;){
   int n=_dos_read(fd,buffer,sizeof buffer);
   if(n<0){fbt_error("cat",path,"read failed",n);status=1;break;}
   if(!n)break;
   if((unsigned)n>sizeof buffer){fbt_error("cat",path,"invalid read result",0);status=1;break;}
   if(!number){if(fbt_emit(buffer,(unsigned)n)<0){status=1;break;}}
   else for(int at=0;at<n;++at){
    if(start){char text[16];fbt_decimal(text,line++,6,' ');fbt_text(text);fbt_text("\t");start=0;}
    fbt_emit(buffer+at,1);if(buffer[at]=='\n')start=1;
   }
   if(fbt_flush()<0){status=1;break;}
  }
  if(close_file&&_dos_close(fd)<0){fbt_error("cat",path,"close failed",0);status=1;}
 }
 if(fbt_flush()<0){fbt_error("cat",NULL,"output failed",0);status=1;}return status;
}
#if !defined(FBT_TEST) && !defined(FBT_LIBRARY)
int main(int argc,char **argv){return fbt_cat(argc,argv);}
#endif
