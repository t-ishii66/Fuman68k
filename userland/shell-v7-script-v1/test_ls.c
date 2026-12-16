#include <assert.h>
#include <string.h>
#include "host_dos.h"
#include "ls_builtin.h"
static char output[2048];static int mode,calls;static struct dos_filbuf *cursor;
void _dos_print(const char *p){assert(strlen(output)+strlen(p)<sizeof output);strcat(output,p);}
int _dos_files(struct dos_filbuf *p,const char *pattern,int attr){assert(!strcmp(pattern,"*.*")&&attr==0x31);cursor=p;memset(p,0,sizeof *p);p->reserved[0]=0x55;calls=1;if(mode==0)return -2;if(mode==6)return -18;if(mode==1)return -15;if(mode==4){memset(p->name,'x',23);return 0;}strcpy(p->name,"HELLO.C");p->atr=0x20;p->filelen=12345;p->date=((2026-1980)<<9)|(12<<5)|16;p->time=(21<<11)|(46<<5);return 0;}
int _dos_nfiles(struct dos_filbuf *p){assert(p==cursor&&p->reserved[0]==0x55);++calls;if(mode==3)return -13;if(calls==2){strcpy(p->name,"WORK");p->atr=0x10;return 0;}if(calls==3){strcpy(p->name,"HIDDEN");p->atr=2;return 0;}if(calls==4){memset(p->name,'x',22);p->name[22]=0;p->atr=0;return 0;}return mode==5?-2:-18;}
int main(void){
assert(fsh_ls_options("ls -l")==5&&fsh_ls_options("ls -F")==6);
assert(fsh_ls_options("ls -l -F")==7&&fsh_ls_options("ls -Fl")==7);
assert(fsh_ls_options("ls -a")==-1&&fsh_ls_options("ls DIR")==-1&&fsh_ls_options("ls.x")==-1);
assert(fsh_ls_options("ls -")==-1&&fsh_ls_options("ls -lDIR")==-1);
assert(fsh_ls_executable("TEST.X",6)&&fsh_ls_executable("TEST.r",6)&&!fsh_ls_executable("TEST.C",6));
mode=2;assert(fsh_list_directory_options(7)==0&&strstr(output,"-rw      12345 2026-12-16 21:46 HELLO.C\r\n")&&strstr(output,"WORK/\r\n"));output[0]=0;
assert(fsh_bare_ls("ls")&&fsh_bare_ls(" \tls\t "));assert(!fsh_bare_ls("")&&!fsh_bare_ls("l")&&!fsh_bare_ls("ls -l")&&!fsh_bare_ls("ls DIR")&&!fsh_bare_ls("A:\\LS.X")&&!fsh_bare_ls("ls.x"));
mode=0;assert(fsh_list_directory()==0&&!output[0]&&calls==1);mode=1;assert(fsh_list_directory()==1&&strstr(output,"search failed"));output[0]=0;mode=2;assert(fsh_list_directory()==0&&calls==5&&!strcmp(output,"HELLO.C\r\nWORK/\r\nxxxxxxxxxxxxxxxxxxxxxx\r\n"));output[0]=0;mode=3;assert(fsh_list_directory()==1&&strstr(output,"search failed"));output[0]=0;mode=5;assert(fsh_list_directory()==0&&calls==5&&strstr(output,"HELLO.C"));output[0]=0;mode=6;assert(fsh_list_directory()==0&&!output[0]);output[0]=0;mode=4;assert(fsh_list_directory()==1&&strstr(output,"invalid directory name")&&calls==1);return 0;}
