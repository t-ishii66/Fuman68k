/* SPDX-License-Identifier: MIT.
 * One editor process in both console and FX. Upstream main.c is compiled with
 * -Dmain=fuman_vim_main; no extra launcher/EXEC allocation is retained. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern void fuman_vim_main(int,char **);
int main(int argc,char **argv)
{
 const char *fx=getenv("FUMAN_FXTERM"),*init=getenv("VIMINIT");
 int graphical=fx&&!strcmp(fx,"1"),terminal=0,at=0;
 char **args;
 if(argc<1||argc>32760)return 2;
 for(int i=1;i<argc;++i)if(!strcmp(argv[i],"-T"))terminal=1;
 if(!init){
  if(setenv("VIMINIT",graphical?"source A:/BIN/FXVIM.RC":"source A:/BIN/VIM.RC",1))return 1;
 }
 args=calloc((size_t)argc+6,sizeof *args);
 if(!args){fputs("vim: insufficient memory\n",stderr);return 1;}
 args[at++]=argv[0];
 if(graphical)args[at++]="-d";
 args[at++]="-n";
 if(!terminal){args[at++]="-T";args[at++]="builtin_x68k";}
 for(int i=1;i<argc;++i)args[at++]=argv[i];
 args[at]=NULL;fuman_vim_main(at,args);free(args);return 0;
}
