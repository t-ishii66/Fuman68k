/* SPDX-License-Identifier: MIT */
#include "base_tools_dos.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int fbt_ls(int,char **);
int fbt_cat(int,char **);
struct node {const char *path;unsigned attr,size;};
static const struct node tree[]={
 {"BIN",16,0},{"HELLO.TXT",32,23},{"SECRET.SYS",2,99},
 {"BIN/Z.X",32,2048},{"BIN/A.TXT",32,12},{"BIN/SUB",16,0},
 {"BIN/SUB/DEEP.C",32,5},{"EMPTY",16,0},{"\x81\x5c",16,0},{"\x81\x5c/JP.TXT",32,7}
};
static char output[32768],errors[4096],search[32][256];
static unsigned out_bytes,err_bytes,queries,opens,closes,read_at;
static int io_fail,read_fail,search_fail;
static const unsigned char payload[]={0,1,'A','\r','\n',0xff,'B','\n'};
static void normalize(const char *in,char *out)
{
 unsigned at=0;if(in[0]&&in[1]==':')in+=2;
 while(in[0]=='.'&&(in[1]=='/'||in[1]=='\\'))in+=2;
 while(*in=='/'||*in=='\\')++in;
 while(*in){unsigned char c=(unsigned char)*in++;
  if((c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc)){out[at++]=(char)c;if(*in)out[at++]=*in++;}
  else out[at++]=c=='\\'?'/':(char)c;
 }
 while(at&&out[at-1]=='/')--at;out[at]=0;
 if(!strcmp(out,"."))out[0]=0;
}
int _dos_chmod(const char *path,int mode)
{
 char clean[256];assert(mode==-1);normalize(path,clean);if(!*clean)return 16;
 for(unsigned i=0;i<sizeof tree/sizeof *tree;++i)if(!strcmp(clean,tree[i].path))return (int)tree[i].attr;
 return -2;
}
static int matches(const char *pattern,const char *name)
{
 const char *slash=strrchr(pattern,'/');unsigned prefix=slash?(unsigned)(slash-pattern+1):0;
 if(strncmp(pattern,name,prefix))return 0;
 name+=prefix;pattern+=prefix;
 if(strchr(name,'/'))return 0;
 if(!strcmp(pattern,"*.*")||!strcmp(pattern,"*"))return 1;
 if(!strcmp(pattern,"*.X")){unsigned n=(unsigned)strlen(name);return n>=2&&!strcmp(name+n-2,".X");}
 return !strcmp(pattern,name);
}
static int next(struct dos_filbuf *f)
{
 unsigned id=f->reserved[0],at=f->reserved[1];assert(id<queries);
 if(search_fail&&at)return -13;
 while(at<sizeof tree/sizeof *tree){unsigned n=at++;f->reserved[1]=(unsigned char)at;
  if(matches(search[id],tree[n].path)){
   const char *name=strrchr(tree[n].path,'/');name=name?name+1:tree[n].path;
   strcpy(f->name,name);f->atr=(unsigned char)tree[n].attr;f->filelen=tree[n].size;
   f->date=(unsigned short)(((2026-1980)<<9)|(12<<5)|18);f->time=(unsigned short)((14<<11)|(22<<5));return 0;
  }
 }
 return -18;
}
int _dos_files(struct dos_filbuf *f,const char *pattern,int attr)
{
 assert(attr==0x37&&queries<32);unsigned id=queries++;normalize(pattern,search[id]);
 memset(f,0,sizeof *f);f->reserved[0]=(unsigned char)id;return next(f);
}
int _dos_nfiles(struct dos_filbuf *f){return next(f);}
int _dos_open(const char *path,int mode)
{assert(mode==0);if(strcmp(path,"DATA")&&strcmp(path,"SECOND"))return -2;++opens;read_at=0;return 7;}
int _dos_close(int fd){assert(fd==7);++closes;return 0;}
int _dos_read(int fd,char *out,int count)
{
 assert((fd==0||fd==7)&&count>0);if(read_fail)return -23;
 unsigned n=sizeof payload-read_at;if(n>3)n=3;if((unsigned)count<n)n=(unsigned)count;
 memcpy(out,payload+read_at,n);read_at+=n;return (int)n;
}
int _dos_write(int fd,const char *text,int count)
{
 assert((fd==1||fd==2)&&count>=0);if(fd==1&&io_fail)return -23;
 unsigned n=(unsigned)count;if(n>3)n=3; /* Force valid partial writes. */
 if(fd==1){assert(out_bytes+n<sizeof output);memcpy(output+out_bytes,text,n);out_bytes+=n;output[out_bytes]=0;}
 else{assert(err_bytes+n<sizeof errors);memcpy(errors+err_bytes,text,n);err_bytes+=n;errors[err_bytes]=0;}
 return (int)n;
}
static void reset(void)
{output[0]=errors[0]=0;out_bytes=err_bytes=queries=opens=closes=read_at=0;io_fail=read_fail=search_fail=0;}
static int ls(int n,const char **args){return fbt_ls(n,(char **)args);}
static int cat(int n,const char **args){return fbt_cat(n,(char **)args);}
int main(void)
{
 const char *dir[]={"ls","BIN"};reset();assert(!ls(2,dir)&&!strcmp(output,"A.TXT\r\nSUB\r\nZ.X\r\n"));
 const char *longdir[]={"ls","-lF","BIN"};reset();assert(!ls(3,longdir)&&strstr(output,"2026-12-18 14:22 A.TXT")&&strstr(output,"SUB/\r\n")&&strstr(output,"Z.X*\r\n"));
 const char *all[]={"ls","-a"};reset();assert(!ls(2,all)&&strstr(output,"SECRET.SYS"));
 const char *bare[]={"ls"};reset();assert(!ls(1,bare)&&!strstr(output,"SECRET.SYS")&&strstr(output,"BIN"));
 const char *glob[]={"ls","BIN/*.X"};reset();assert(!ls(2,glob)&&!strcmp(output,"BIN/Z.X\r\n"));
 const char *multi[]={"ls","BIN/A.TXT","HELLO.TXT"};reset();assert(!ls(3,multi)&&!strcmp(output,"BIN/A.TXT\r\nHELLO.TXT\r\n"));
 const char *self[]={"ls","-ld","BIN"};reset();assert(!ls(3,self)&&strstr(output,"2026-12-18 14:22 BIN"));
 const char *reverse[]={"ls","-r","BIN"};reset();assert(!ls(3,reverse)&&!strcmp(output,"Z.X\r\nSUB\r\nA.TXT\r\n"));
 const char *human[]={"ls","-lhS","BIN"};reset();assert(!ls(3,human)&&strstr(output,"2K 2026-12-18")&&strstr(output,"Z.X")<strstr(output,"A.TXT"));
 const char *recursive[]={"ls","-R","BIN"};reset();assert(!ls(3,recursive)&&strstr(output,"BIN/SUB:\r\nDEEP.C"));
 const char *empty[]={"ls","EMPTY"};reset();assert(!ls(2,empty)&&!out_bytes);
 const char *missing[]={"ls","MISSING"};reset();assert(ls(2,missing)==1&&strstr(errors,"no such file or directory")&&!out_bytes);
 const char *bad[]={"ls","-z"};reset();assert(ls(2,bad)==2&&strstr(errors,"unsupported option"));
 const char *sjis[]={"ls","\x81\x5c"};reset();assert(!ls(2,sjis)&&!strcmp(output,"JP.TXT\r\n"));
 reset();search_fail=1;assert(ls(2,dir)==1&&strstr(errors,"directory search failed"));
 reset();io_fail=1;assert(ls(2,dir)==1&&strstr(errors,"output failed"));
 const char *binary[]={"cat","DATA","SECOND"};reset();assert(!cat(3,binary)&&opens==2&&closes==2&&out_bytes==2*sizeof payload&&!memcmp(output,payload,sizeof payload)&&!memcmp(output+sizeof payload,payload,sizeof payload));
 const char *numbered[]={"cat","-n","DATA"};reset();assert(!cat(3,numbered)&&out_bytes>sizeof payload&&!memcmp(output,"     1\t",7));
 const char *stdin_args[]={"cat","-"};reset();assert(!cat(2,stdin_args)&&!opens&&!closes&&out_bytes==sizeof payload);
 const char *continued[]={"cat","BAD","DATA"};reset();assert(cat(3,continued)==1&&strstr(errors,"cannot open")&&out_bytes==sizeof payload&&closes==1);
 reset();read_fail=1;assert(cat(3,binary)==1&&closes==2&&strstr(errors,"read failed"));
 reset();io_fail=1;assert(cat(3,binary)==1&&closes==2&&strstr(errors,"output failed"));
 puts("PASS external LS/CAT: directory operands, options, wildcard, multiple files, SJIS trail, recursive search, failures, binary data and partial IO");return 0;
}
