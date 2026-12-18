/* SPDX-License-Identifier: MIT. Validate editor startup without a guest OS. */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
int fuman_vim_entry(int,char **);
static const char *expected[16];
static unsigned calls;
void fuman_vim_main(int argc,char **argv)
{
 unsigned i=0;while(expected[i]){assert((int)i<argc);assert(!strcmp(argv[i],expected[i]));++i;}
 assert((int)i==argc&&!argv[i]);++calls;
}
static void words(const char *const *values)
{unsigned i=0;do{expected[i]=values[i];}while(values[i++]);}
int main(void)
{
 char *plain[]={"vim","HELLO.TXT",NULL};
 const char *normal[]={"vim","-n","-T","builtin_x68k","HELLO.TXT",NULL};
 unsetenv("VIMINIT");unsetenv("FUMAN_FXTERM");words(normal);
 assert(!fuman_vim_entry(2,plain)&&calls==1);
 assert(!strcmp(getenv("VIMINIT"),"source A:/BIN/VIM.RC"));
 const char *fx[]={"vim","-d","-n","-T","builtin_x68k","HELLO.TXT",NULL};
 unsetenv("VIMINIT");setenv("FUMAN_FXTERM","1",1);words(fx);
 assert(!fuman_vim_entry(2,plain)&&calls==2);
 assert(!strcmp(getenv("VIMINIT"),"source A:/BIN/FXVIM.RC"));
 setenv("VIMINIT","set ruler",1);assert(!fuman_vim_entry(2,plain));
 assert(!strcmp(getenv("VIMINIT"),"set ruler"));
 setenv("VIMINIT","",1);assert(!fuman_vim_entry(2,plain));
 assert(!strcmp(getenv("VIMINIT"),""));
 char *custom[]={"vim","-T","vt100","+12","A:/SPACE NAME.TXT",NULL};
 const char *custom_expected[]={"vim","-d","-n","-T","vt100","+12","A:/SPACE NAME.TXT",NULL};
 words(custom_expected);assert(!fuman_vim_entry(5,custom));
 assert(fuman_vim_entry(0,plain)==2&&fuman_vim_entry(32761,plain)==2);
 puts("PASS Vim entry: console/FX routing, default RC, user VIMINIT/terminal and argv preservation");
 return 0;
}
