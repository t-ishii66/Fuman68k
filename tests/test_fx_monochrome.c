/* SPDX-License-Identifier: MIT */
#include "../userland/fx-window/monochrome.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
 for(unsigned a=0;a<32;++a)for(unsigned b=0;b<32;++b){
  unsigned fg=a,bg=b;fxmono_glyph(&fg,&bg);
  assert((fg==0||fg==15)&&(bg==0||bg==15));
  assert((fg==bg)==((a&15U)==(b&15U)));
  assert((bg!=0)==fxmono_white(b));
 }
 assert(!fxmono_white(0)&&!fxmono_white(1)&&!fxmono_white(4)&&fxmono_white(8)&&fxmono_white(15));
 puts("PASS monochrome: ANSI ink/paper contrast and intentional equal colors");return 0;
}
