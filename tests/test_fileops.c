/* SPDX-License-Identifier: MIT. File operations: failure paths and exact IO. */
#include "base_tools_dos.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int fbt_fileops(const char *,int,char **);
static const char input[]={0,1,'\r','\n',(char)255,'z'};
static char output[64];static int present,read_at,written,write_fail,read_fail,deleted,renamed,dirs,close_fail;
int _dos_chmod(const char *p,int m){assert(m==-1);if(!strcmp(p,"SRC"))return 32;if(!strcmp(p,"DIR"))return 16;if(!strcmp(p,"DENIED"))return -19;return present?32:-2;}
int _dos_open(const char *p,int m){assert(!strcmp(p,"SRC")&&m==0);return 3;}
int _dos_newfile(const char *p,int m){assert(!strcmp(p,"DST")&&m==32);assert(!present);present=1;return 4;}
int _dos_close(int fd){assert(fd==3||fd==4);return close_fail?-1:0;}
int _dos_read(int fd,char *p,int n){assert(fd==3&&n>=6);if(read_fail)return -5;int len=(int)sizeof input-read_at;if(len){memcpy(p,input+read_at,(unsigned)len);read_at+=len;}return len;}
int _dos_write(int fd,const char *p,int n){if(fd<3)return n;assert(fd==4);if(write_fail)return -23;if(n>2)n=2;memcpy(output+written,p,(unsigned)n);written+=n;return n;}
int _dos_delete(const char *p){++deleted;if(!strcmp(p,"DST")){present=0;return 0;}return !strcmp(p,"BAD")?-2:0;}
int _dos_rename(const char *a,const char *b){assert(!strcmp(a,"SRC")&&!strcmp(b,"DST"));++renamed;return 0;}
int _dos_mkdir(const char *p){++dirs;return !strcmp(p,"BAD")?-19:0;}
int _dos_rmdir(const char *p){++dirs;return !strcmp(p,"BAD")?-12:0;}
static void reset(void){present=read_at=written=write_fail=read_fail=deleted=renamed=dirs=close_fail=0;memset(output,0,sizeof output);}
int main(void){
 char *copy[]={"cp","SRC","DST"},*bad[]={"cp","SRC","DENIED"},*dir[]={"cp","DIR","DST"},*many[]={"rm","ONE","BAD","TWO"},*option[]={"rm","-r","ONE"},*literal[]={"rm","--","-file"};
 reset();assert(!fbt_fileops("cp",3,copy));assert(present&&written==sizeof input&&!memcmp(input,output,sizeof input));
 assert(fbt_fileops("cp",3,copy)==1&&written==sizeof input); /* No overwrite. */
 reset();write_fail=1;assert(fbt_fileops("cp",3,copy)==1&&!present&&deleted==1);
 reset();read_fail=1;assert(fbt_fileops("cp",3,copy)==1&&!present&&deleted==1);
 reset();close_fail=1;assert(fbt_fileops("cp",3,copy)==1&&!present&&deleted==1);
 reset();assert(fbt_fileops("cp",3,bad)==1&&!present);assert(fbt_fileops("cp",3,dir)==1&&!present);
 reset();assert(!fbt_fileops("mv",3,copy)&&renamed==1);present=1;assert(fbt_fileops("mv",3,copy)==1&&renamed==1);
 reset();assert(fbt_fileops("rm",4,many)==1&&deleted==3);assert(fbt_fileops("rm",3,option)==2&&deleted==3);assert(!fbt_fileops("rm",3,literal)&&deleted==4);
 reset();assert(fbt_fileops("mkdir",4,many)==1&&dirs==3);assert(fbt_fileops("rmdir",4,many)==1&&dirs==6);
 puts("PASS file commands: binary/partial IO, no overwrite, failure cleanup, rename and multiple paths");
}
