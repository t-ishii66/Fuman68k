/* SPDX-License-Identifier: MIT */
#include "common.h"
#include <string.h>
static unsigned char buffer[4096];
static unsigned used;
static int failed;
void fbt_reset(void){used=0;failed=0;}
static int write_all(int fd,const void *data,unsigned n)
{
 const char *p=data;
 while(n){int wrote=_dos_write(fd,p,(int)n);if(wrote<=0||(unsigned)wrote>n)return -1;p+=wrote;n-=(unsigned)wrote;}
 return 0;
}
int fbt_flush(void)
{if(used&&!failed&&write_all(1,buffer,used)<0)failed=1;used=0;return failed?-1:0;}
int fbt_emit(const void *data,unsigned n)
{
 const unsigned char *p=data;
 while(n&&!failed){unsigned room=sizeof buffer-used,copy=n<room?n:room;memcpy(buffer+used,p,copy);used+=copy;p+=copy;n-=copy;if(used==sizeof buffer)(void)fbt_flush();}
 return failed?-1:0;
}
int fbt_text(const char *text){return fbt_emit(text,(unsigned)strlen(text));}
void fbt_decimal(char *out,uint32_t value,unsigned width,char pad)
{
 char reverse[10];unsigned n=0,at=0;
 do{reverse[n++]=(char)('0'+value%10U);value/=10U;}while(value);
 while(width>n){out[at++]=pad;--width;}
 while(n){out[at++]=reverse[--n];}out[at]=0;
}
static void err_text(const char *s){(void)write_all(2,s,(unsigned)strlen(s));}
void fbt_error(const char *command,const char *path,const char *reason,int code)
{
 char number[16];(void)fbt_flush();err_text(command);err_text(": ");
 if(path){err_text(path);err_text(": ");}err_text(reason);
 if(code<0){err_text(" (DOS -");fbt_decimal(number,0U-(uint32_t)code,0,' ');err_text(number);err_text(")");}
 err_text("\r\n");
}
int fbt_path(char *out,unsigned capacity,const char *prefix,const char *name)
{
 unsigned n=(unsigned)strlen(prefix),m=(unsigned)strlen(name);
 if(n+m>=capacity)return -1;
 memcpy(out,prefix,n);memcpy(out+n,name,m+1);return 0;
}
