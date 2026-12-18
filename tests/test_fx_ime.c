/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../userland/fx-window/ime.h"
static int active[2],choice[2],ends;
static int begin(int c,const uint16_t *text,unsigned n)
{assert(c>=0&&c<2&&text&&n);active[c]=1;choice[c]=0;return 1;}
static int next(int c){assert(active[c]);++choice[c];return 0;}
static int render(int c,unsigned clauses,unsigned char *out,unsigned cap)
{assert(active[c]&&clauses==1);if(cap<3)return -1;out[0]=0x93;out[1]=(unsigned char)(0xfa+choice[c]);out[2]=0;return 2;}
static void end(int c){assert(active[c]);active[c]=0;++ends;}
static const struct fxime_engine engine={begin,next,render,end};
static struct fxime ime;static struct fxime_result result;
static int key(unsigned t,unsigned k){return fxime_key(&ime,t,k,&result);}
int main(void)
{
 unsigned char text[FXIME_BYTES];int i;
 assert(fxime_open(&ime,0)==0);assert(key(0,'a')==0&&key(0,0)==0);fxime_close(&ime);
 fxime_initialize(&ime,&engine,0,1);
 assert(key(0,'a')==0&&key(0,0)==1&&fxime_enabled(&ime,0));
 assert(!fxime_enabled(&ime,1));assert(key(0,'k')==1);
 assert(fxime_preedit(&ime,0,text,sizeof text)==1&&!strcmp((char *)text,"k"));
 assert(key(0,'a')==1&&fxime_preedit(&ime,0,text,sizeof text)==2&&text[0]==0x82&&text[1]==0xa9);
 assert(key(1,0)==1&&key(1,'n')==1&&key(1,'i')==1);
 assert(key(0,32)==1&&active[0]&&!active[1]);
 assert(key(0,32)==1&&choice[0]==1);
 assert(key(1,32)==1&&active[1]);
 assert(key(0,13)==1&&result.bytes==2&&result.commit[0]==0x93&&result.commit[1]==0xfb);
 assert(!active[0]&&active[1]);
 assert(key(1,8)==1&&!active[1]); /* Cancel conversion, retain reading. */
 assert(fxime_preedit(&ime,1,text,sizeof text)==2);
 assert(key(1,8)==1&&fxime_preedit(&ime,1,text,sizeof text)==0);
 assert(key(1,8)==0&&key(1,13)==0&&key(1,32)==0);
 assert(key(0,'n')==1&&key(0,13)==1&&result.bytes==2&&result.commit[1]==0xf1);
 assert(key(0,'k')==1&&key(0,13)==-1); /* Incomplete prefix retained. */
 assert(key(0,27)==1&&key(0,27)==0);
 for(i=0;i<255;++i)assert(key(0,'a')==1);
 assert(key(0,'a')==-1&&ime.terminal[0].compose.length==255);
 assert(key(0,0)==1&&!fxime_enabled(&ime,0));
 assert(fxime_preedit(&ime,0,text,sizeof text)==0);
 assert(key(2,0)==-1);assert(fxime_preedit(&ime,2,text,sizeof text)==-1);
 assert(key(1,'a')==1&&key(1,32)==1);fxime_close(&ime);assert(!active[1]&&ends==3);
 puts("PASS FX IME isolated contexts, toggle, kana/SJIS, candidates, cancel, limits, ASCII fallback");return 0;
}
