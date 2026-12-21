/* SPDX-License-Identifier: MIT */
/* Short-read fixture and console/file distinction. */
#include "base_tools_dos.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int fbt_text_tool(const char *,int,char **);
static const char *files[2];static unsigned sizes[2],positions[2];static char output[131072];static unsigned used,keys;static int console,key,read_error;
int _dos_open(const char *p,int mode){assert(mode==0);if(!strcmp(p,"A")){positions[0]=0;return 3;}if(!strcmp(p,"B")){positions[1]=0;return 4;}return -2;}
int _dos_close(int fd){assert(fd==3||fd==4);return 0;}
int _dos_read(int fd,char *p,int n){if(read_error)return -5;unsigned f=fd==4?1:0,left=sizes[f]-positions[f];if(left>(unsigned)n)left=(unsigned)n;if(left>3)left=3;memcpy(p,files[f]+positions[f],left);positions[f]+=left;return (int)left;}
int _dos_write(int fd,const char *p,int n){if(fd==2)return n;assert(fd==1&&used+(unsigned)n<sizeof output);memcpy(output+used,p,(unsigned)n);used+=(unsigned)n;output[used]=0;return n;}
int _dos_ioctrlgt(int fd){assert(fd==1);return console?0x80:0;}
int _dos_inpout(int mode){assert(mode==0xff);++keys;return key;}
static void reset(const char *a,const char *b){files[0]=a;files[1]=b;sizes[0]=(unsigned)strlen(a);sizes[1]=(unsigned)strlen(b);positions[0]=positions[1]=used=keys=0;console=read_error=0;key=' ';output[0]=0;}
static int run(const char *tool,const char *a,const char *b,const char *c){char *args[]={(char *)tool,(char *)a,(char *)b,(char *)c};return fbt_text_tool(tool,c?4:b?3:a?2:1,args);}
int main(void)
{
 reset("a\nb","a\nb");assert(!run("fc","A","B",NULL)&&strstr(output,"identical"));
 reset("a\nb","a\nc");assert(run("fc","/B","A","B")==1&&strstr(output,"byte 2"));
 reset("short","shorter");assert(run("fc","A","B",NULL)==1);
 reset("same","same");read_error=1;assert(run("fc","A","B",NULL)==2);
 reset("alpha\r\nBETA\r\nlast","x");assert(!run("find","/IN","beta","A")&&!strcmp(output,"2:BETA\r\n"));
 reset("alpha\nBETA\nlast","x");assert(!run("find","/VC","alpha","A")&&!strcmp(output,"2\r\n"));
 reset("alpha\nBETA\nlast","x");assert(run("find","absent","A",NULL)==1&&!used);
 reset("tail without newline","x");assert(!run("find","tail","A",NULL)&&!strcmp(output,"tail without newline\r\n"));
 reset("b\r\nA\r\nc","x");assert(!run("sort","A",NULL,NULL)&&!strcmp(output,"A\r\nb\r\nc\r\n"));
 reset("b\nA\nc\n","x");assert(!run("sort","/R","A",NULL)&&!strcmp(output,"c\r\nb\r\nA\r\n"));
 reset("2b\n1c\n3a","x");assert(!run("sort","/+2","A",NULL)&&!strcmp(output,"3a\r\n2b\r\n1c\r\n"));
 static char huge[65538];memset(huge,'x',sizeof huge-1);huge[sizeof huge-1]=0;reset(huge,"");assert(run("sort","A",NULL,NULL)==2&&!used);
 reset("x\ny","");assert(run("sort","/+0","A",NULL)==2&&!used);
 static char lines[512];lines[0]=0;for(unsigned i=0;i<30;++i)strcat(lines,"line\n");strcat(lines,"END\n");
 reset(lines,"");assert(!run("more","A",NULL,NULL)&&strstr(output,"END")&&!keys);
 reset(lines,"");console=1;assert(!run("more","A",NULL,NULL)&&strstr(output,"END")&&keys==1);
 reset(lines,"");console=1;key='q';assert(!run("more","A",NULL,NULL)&&!strstr(output,"END")&&keys==1);
 reset(lines,"");console=1;key=3;assert(run("more","A",NULL,NULL)==130);
 reset("","");assert(!run("sort","A",NULL,NULL)&&!used);
 reset("\201a\n","");assert(run("find","/I","A","A")==1&&!used);
 reset("\201a\n","");assert(!run("find","/I","\201a","A")&&used==4);
 puts("PASS FC/FIND/SORT/MORE: short reads, binary difference, literal filtering, CRLF/EOF, sorting bounds, redirected output and paging keys");return 0;
}
