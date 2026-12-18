/* SPDX-License-Identifier: MIT */
#include "../userland/fx-window/grayscale.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
 unsigned last=0;
 for(unsigned i=0;i<16;++i){
  unsigned p=fxgray_palette(i),g=(p>>11)&31U,r=(p>>6)&31U,b=(p>>1)&31U;
  assert(g==r&&r==b&&!(p&1U));
  if(i)assert(g>last);
  assert(g*15U<=i*31U+7U&&g*15U+15U>i*31U+7U);
  last=g;
 }
 assert(fxgray_palette(0)==0&&fxgray_palette(15)==0xfffe);
 puts("PASS sixteen distinct monotonic grayscale GRBI entries and black/white endpoints");return 0;
}
