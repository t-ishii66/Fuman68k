/* SPDX-License-Identifier: MIT */
/* Original bounded Human-style text utilities. */
#include "common.h"
#include <stdlib.h>
#include <string.h>
#define LINE_BYTES 4096U
#define SORT_BYTES 65536U
#define SORT_LINES 4096U
static int fail(const char *command,const char *path,const char *why,int code)
{fbt_error(command,path,why,code);return 2;}
static int option(const char *p,const char *word)
{for(;*p&&*word;++p,++word){unsigned c=(unsigned char)*p;if(c>='a'&&c<='z')c-=32;if(c!=(unsigned char)*word)return 0;}return !*p&&!*word;}
static void number(uint32_t n){char text[16];fbt_decimal(text,n,0,' ');fbt_text(text);}
static int open_input(const char *path){return !path||!strcmp(path,"-")?0:_dos_open(path,0);}
static int close_input(int fd){return fd==0?0:_dos_close(fd);}
static int read_block(int fd,char *out,unsigned capacity)
{
 unsigned used=0;while(used<capacity){int n=_dos_read(fd,out+used,(int)(capacity-used));if(n<0||(unsigned)n>capacity-used)return -1;if(!n)break;used+=(unsigned)n;}return (int)used;
}
static int compare_files(int argc,char **argv)
{
 int first=1;if(first<argc&&option(argv[first],"/B"))++first;
 if(argc-first!=2)return fail("fc",NULL,"use FC [/B] FILE1 FILE2; comparison is binary",0);
 int a=open_input(argv[first]);if(a<0)return fail("fc",argv[first],"cannot open",a);
 int b=open_input(argv[first+1]);if(b<0){(void)close_input(a);return fail("fc",argv[first+1],"cannot open",b);}
 int status=0;uint32_t offset=0;char x[1024],y[1024];
 for(;;){int n=read_block(a,x,sizeof x),m=read_block(b,y,sizeof y);
  if(n<0||m<0){status=fail("fc",NULL,"read failed",0);break;}
  unsigned common=(unsigned)(n<m?n:m),i=0;while(i<common&&x[i]==y[i])++i;
  if(i<common||n!=m){fbt_text("Files differ at byte ");number(offset+i);fbt_text("\r\n");status=1;break;}
  if(!n){fbt_text("Files are identical\r\n");break;}
  if(offset>0x7fffffffUL-(unsigned)n){status=fail("fc",NULL,"file size limit",0);break;}offset+=(unsigned)n;
 }
 int ca=close_input(a),cb=close_input(b);if(ca<0||cb<0)status=2;
 if(fbt_flush()<0)status=2;
 return status;
}
static int lead(unsigned c){return (c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);}
static int contains(const char *line,unsigned bytes,const char *pattern,int insensitive)
{
 unsigned size=(unsigned)strlen(pattern);if(size>bytes)return 0;
 for(unsigned at=0;at<=bytes-size;){unsigned i=0;
  for(;i<size;++i){unsigned a=(unsigned char)line[at+i],b=(unsigned char)pattern[i];
   if(lead(a)&&at+i+1<bytes){if(a!=b||i+1>=size||line[at+i+1]!=pattern[i+1])break;++i;continue;}
   if(insensitive){if(a>='a'&&a<='z')a-=32;if(b>='a'&&b<='z')b-=32;}if(a!=b)break;
  }if(i==size)return 1;
  at+=lead((unsigned char)line[at])&&at+1<bytes?2:1;
 }return 0;
}
static int find_text(int argc,char **argv)
{
 int first=1,inverse=0,insensitive=0,numbered=0,count_only=0;
 for(;first<argc&&argv[first][0]=='/';++first){const char *p=argv[first]+1;if(!*p)return fail("find",NULL,"invalid option",0);
  for(;*p;++p){unsigned c=(unsigned char)*p;if(c>='a'&&c<='z')c-=32;
   if(c=='V')inverse=1;else if(c=='I')insensitive=1;else if(c=='N')numbered=1;else if(c=='C')count_only=1;else return fail("find",argv[first],"unsupported option",0);
  }
 }
 if(first==argc)return fail("find",NULL,"use FIND [/I] [/V] [/N] [/C] TEXT [FILE ...]",0);
 const char *pattern=argv[first++];if(strlen(pattern)>LINE_BYTES)return fail("find",NULL,"pattern too long",0);
 unsigned matches=0;int status=0;unsigned files=(unsigned)(argc-first);if(!files)files=1;
 for(unsigned file=0;file<files;++file){const char *path=first<argc?argv[first+(int)file]:NULL;int fd=open_input(path);if(fd<0){status=fail("find",path,"cannot open",fd);break;}
  char input[1024],line[LINE_BYTES+1];unsigned used=0,line_no=0;int finish=0;
  while(!finish){int n=_dos_read(fd,input,sizeof input);if(n<0||(unsigned)n>sizeof input){status=fail("find",path,"read failed",n);break;}
   if(!n)finish=1;
   for(int i=0;i<n||(!n&&used);++i){unsigned c=n?(unsigned char)input[i]:'\n';
    if(c=='\n'){
     unsigned bytes=used;if(bytes&&line[bytes-1]=='\r')--bytes;++line_no;
     if(contains(line,bytes,pattern,insensitive)!=inverse){++matches;if(!count_only){if(numbered){number(line_no);fbt_text(":");}fbt_emit(line,bytes);fbt_text("\r\n");}}
     used=0;if(!n)break;
    }else if(!c||used==LINE_BYTES){status=fail("find",path,"NUL or line exceeds 4096 bytes",0);finish=1;break;}
    else line[used++]=(char)c;
   }
   if(status||fbt_flush()<0){status=2;break;}
  }
  if(close_input(fd)<0)status=2;
  if(status)break;
 }
 if(!status&&count_only){number(matches);fbt_text("\r\n");}
 if(fbt_flush()<0)status=2;
 return status?status:matches?0:1;
}
static unsigned column;static int reverse_order;
static int compare_lines(const void *va,const void *vb)
{
 const unsigned char *a=(const unsigned char *)*(char *const *)va,*b=(const unsigned char *)*(char *const *)vb;
 unsigned na=(unsigned)strlen((const char *)a),nb=(unsigned)strlen((const char *)b);a+=column<na?column:na;b+=column<nb?column:nb;
 int result=0;
 while(*a&&*b){unsigned x=*a++,y=*b++;
  if(x==y&&((x>=0x81&&x<=0x9f)||(x>=0xe0&&x<=0xfc))&&*a&&*b){if(*a!=*b){result=*a<*b?-1:1;break;}++a;++b;continue;}
  if(x>='a'&&x<='z')x-=32;
  if(y>='a'&&y<='z')y-=32;
  if(x!=y){result=x<y?-1:1;break;}
 }
 if(!result)result=*a?1:*b?-1:0;
 return reverse_order?-result:result;
}
static int sort_text(int argc,char **argv)
{
 int first=1;column=0;reverse_order=0;
 for(;first<argc&&argv[first][0]=='/';++first){
  if(option(argv[first],"/R")){reverse_order=1;continue;}
  const char *p=argv[first];if(p[1]!='+'||!p[2])return fail("sort",p,"use SORT [/R] [/+COLUMN] [FILE]",0);
  unsigned n=0;for(p+=2;*p;++p){if(*p<'0'||*p>'9'||n>4096)return fail("sort",NULL,"invalid byte column",0);n=n*10+(unsigned)(*p-'0');}
  if(!n||n>4096)return fail("sort",NULL,"column must be 1..4096",0);
  column=n-1;
 }
 if(argc-first>1)return fail("sort",NULL,"expected one input file",0);
 int fd=open_input(first<argc?argv[first]:NULL);if(fd<0)return fail("sort",NULL,"cannot open",fd);
 char *data=malloc(SORT_BYTES+2);char **lines=malloc(SORT_LINES*sizeof *lines);int status=0,n=-1;
 if(!data||!lines){status=fail("sort",NULL,"not enough memory",0);goto done;}
 n=read_block(fd,data,SORT_BYTES+1);if(n<0||(unsigned)n>SORT_BYTES||memchr(data,0,(unsigned)n)){status=fail("sort",NULL,"read failed, NUL or input exceeds 64 KiB",0);goto done;}
 data[n]=0;unsigned count=0;char *line=data;
 for(int i=0;i<n;++i)if(data[i]=='\n'){
  if(count==SORT_LINES){status=fail("sort",NULL,"more than 4096 lines",0);goto done;}
  data[i]=0;if(i&&data[i-1]=='\r')data[i-1]=0;lines[count++]=line;line=data+i+1;
 }
 if(line<data+n){if(count==SORT_LINES){status=fail("sort",NULL,"more than 4096 lines",0);goto done;}lines[count++]=line;}
 qsort(lines,count,sizeof *lines,compare_lines);
 for(unsigned i=0;i<count;++i){fbt_text(lines[i]);fbt_text("\r\n");}
 if(fbt_flush()<0)status=2;
done:if(close_input(fd)<0)status=2;free(lines);free(data);return status;
}
static int more_text(int argc,char **argv)
{
 if(argc>2)return fail("more",NULL,"use MORE [FILE]",0);
 int fd=open_input(argc==2?argv[1]:NULL);if(fd<0)return fail("more",NULL,"cannot open",fd);
 int device=_dos_ioctrlgt(1),status=0;unsigned rows=0,budget=23;char data[512];
 for(;;){int n=_dos_read(fd,data,sizeof data);if(n<0||(unsigned)n>sizeof data){status=fail("more",NULL,"read failed",n);break;}if(!n)break;
  for(int i=0;i<n;++i){fbt_emit(data+i,1);
   if(data[i]=='\n'&&device>=0&&(device&0x80)&&++rows>=budget){fbt_text("-- More --");if(fbt_flush()<0){status=2;goto done;}
    int key;do{key=_dos_inpout(0xff);}while(!key);
    fbt_text("\r          \r");rows=0;budget=key==13||key==10?1:23;
    if(key==3){status=130;goto done;}if(key=='q'||key=='Q'||key==27)goto done;
   }
  }
 }
done:if(close_input(fd)<0)status=2;if(fbt_flush()<0)status=2;
 return status;
}
int fbt_text_tool(const char *command,int argc,char **argv)
{
 fbt_reset();
 if(argc==2&&(!strcmp(argv[1],"--help")||!strcmp(argv[1],"/?"))){
  fbt_text(!strcmp(command,"fc")?"FC [/B] FILE1 FILE2\r\nBinary comparison; exit 0 equal, 1 different, 2 error.\r\n":!strcmp(command,"find")?"FIND [/I] [/V] [/N] [/C] TEXT [FILE ...]\r\nLiteral text, ASCII-only /I folding; maximum line 4096 bytes.\r\n":!strcmp(command,"sort")?"SORT [/R] [/+COLUMN] [FILE]\r\n64 KiB/4096 lines, ASCII-insensitive order, byte columns, CRLF output.\r\n":"MORE [FILE]\r\n23 newline-terminated lines per page on a console; Space next page, Enter next line, Q quit.\r\n");return fbt_flush()<0?2:0;
 }
 if(!strcmp(command,"fc"))return compare_files(argc,argv);
 if(!strcmp(command,"find"))return find_text(argc,argv);
 if(!strcmp(command,"sort"))return sort_text(argc,argv);
 return more_text(argc,argv);
}
#ifndef FBT_TEST
unsigned int _stack_size=32768;
unsigned int _heap_size=262144;
int main(int argc,char **argv){return fbt_text_tool(FBT_TEXT_COMMAND,argc,argv);}
#endif
