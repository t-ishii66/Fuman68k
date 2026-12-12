#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "host_dos.h"
#include "echo_builtin.h"
static char output[8192],last_query[260];
static struct {char name[23];unsigned char attr;} items[160];
static unsigned count,index_at,calls;static int mode;static struct dos_filbuf *cursor;
void _dos_print(const char *s){assert(strlen(output)+strlen(s)<sizeof output);strcat(output,s);}
static int deliver(struct dos_filbuf *f)
{
 memset(f,0,sizeof *f);f->reserved[0]=0x5a;
 if(mode==3){memset(f->name,'x',sizeof f->name);return 0;}
 if(mode==4){strcpy(f->name,"HIDDEN");f->atr=2;return 0;}
 if(index_at>=count)return -18;
 strcpy(f->name,items[index_at].name);f->atr=items[index_at++].attr;return 0;
}
int _dos_files(struct dos_filbuf *f,const char *query,int attr)
{
 assert(attr==0x31);strcpy(last_query,query);cursor=f;index_at=0;++calls;
 if(mode==1)return -15;
 if(mode==5)return -3;
 if(!count&&!mode)return -2;
 return deliver(f);
}
int _dos_nfiles(struct dos_filbuf *f)
{assert(f==cursor&&f->reserved[0]==0x5a);++calls;if(mode==2)return -15;return deliver(f);}
static void reset(void){memset(items,0,sizeof items);count=index_at=calls=0;mode=0;output[0]=last_query[0]=0;}
static void add(const char *name,unsigned char attr){assert(count<160&&strlen(name)<23);strcpy(items[count].name,name);items[count++].attr=attr;}
static void expect(const char *text,const char *wanted)
{output[0]=0;assert(fsh_echo_run(text)==0);assert(!strcmp(output,wanted));}
int main(void)
{
 unsigned i;char too_long[258];
 reset();expect("","\r\n");expect("hello\tworld","hello world\r\n");
 expect("\\*","*\r\n");expect("'*'","*\r\n");expect("\"*\"","*\r\n");assert(calls==0);
 expect("a\" b\"c","a bc\r\n");expect("'' x"," x\r\n");expect("a\\ ","a \r\n");
 expect("'B:\\WORK\\HELLO'","B:\\WORK\\HELLO\r\n");
 expect("\"B:\\WORK\\HELLO\"","B:\\WORK\\HELLO\r\n");
 expect("\"a\\\"b\"","a\"b\r\n");expect("'$1' \"$1\"","$1 $1\r\n");
 expect("-n hello world","hello world");expect("-n","");expect("-e \\n","-e n\r\n");
 add("Z.C",0x20);add("A.TXT",1);add("README",0x20);add("DIR",0x10);add(".DOT",0x20);add(".",0x10);add("..",0x10);add("HIDDEN",2);add("SYSTEM",4);add("VOLUME",8);
 expect("*","A.TXT DIR README Z.C\r\n");assert(!strcmp(last_query,"*.*"));
 expect("*.c","Z.C\r\n");expect("?.TXT","A.TXT\r\n");expect("NOMATCH*","NOMATCH*\r\n");
 expect(".*",".DOT\r\n");expect("B:/WORK/*.c","B:/WORK/Z.C\r\n");assert(!strcmp(last_query,"B:\\WORK\\*.*"));
 expect("\"B:\\WORK\\\\\"*.c","B:\\WORK\\Z.C\r\n");
 reset();add("A*C",0x20);add("ABC",0x20);expect("A\\**","A*C\r\n");
 reset();add("\x82\xa0.C",0x20);expect("?.c","\x82\xa0.C\r\n");
 reset();add("\x95\x5cX",0x20);expect("\x95\x5c*","\x95\x5cX\r\n");assert(!strcmp(last_query,"*.*"));
 reset();expect("missing*","missing*\r\n");mode=5;expect("missingdir/*","missingdir/*\r\n");
 reset();assert(fsh_echo_run("before 'unfinished")==2&&strstr(output,"invalid quoting")&&!strstr(output,"before"));
 reset();assert(fsh_echo_run("before \\")==2&&strstr(output,"invalid quoting")&&!strstr(output,"before"));
 reset();assert(fsh_echo_run("dir*/x")==2&&strstr(output,"directory wildcards")&&calls==0);
 reset();mode=1;assert(fsh_echo_run("before *")==1&&strstr(output,"search failed")&&!strstr(output,"before"));
 reset();add("A",0x20);mode=2;assert(fsh_echo_run("before *")==1&&strstr(output,"search failed")&&!strstr(output,"before"));
 reset();mode=3;assert(fsh_echo_run("*")==1&&strstr(output,"invalid directory name"));
 reset();mode=4;assert(fsh_echo_run("*")==2&&strstr(output,"limit exceeded")&&calls==2049);
 reset();for(i=0;i<129;++i){char name[23];snprintf(name,sizeof name,"F%03u",i);add(name,0x20);}assert(fsh_echo_run("before *")==2&&strstr(output,"limit exceeded")&&!strstr(output,"before"));
 reset();for(i=0;i<128;++i){char name[23];snprintf(name,sizeof name,"LONGFILENAME%010u",i);add(name,0x20);}assert(fsh_echo_run("before * *")==2&&strstr(output,"limit exceeded")&&!strstr(output,"before"));
 reset();memset(too_long,'a',256);too_long[256]=0;assert(fsh_echo_run(too_long)==2&&strstr(output,"word too long"));
 puts("PASS echo literal/quotes/escapes/visible DOS glob/sort/no-match/SJIS/errors/atomic limits");return 0;
}
