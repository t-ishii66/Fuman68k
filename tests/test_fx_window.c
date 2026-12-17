/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "../userland/fx-window/window.h"
static struct fxw_manager manager;
static void invariant(const struct fxw_manager *m)
{
 unsigned i,j,visible=0,seen=0;
 assert(m->count<=FXW_MAX_WINDOWS);
 for(i=0;i<FXW_MAX_WINDOWS;++i){const struct fxw_window *w=&m->windows[i];
  if(w->active){assert(w->rect.x>=0&&w->rect.y>=0&&w->rect.w>0&&w->rect.h>0);
   assert(w->rect.x<=m->width-w->rect.w&&w->rect.y<=m->height-w->rect.h);
   if(!w->minimized)++visible;
  }
 }
 assert(visible==m->count);
 for(i=0;i<m->count;++i){unsigned n=m->z[i];assert(n<FXW_MAX_WINDOWS&&!(seen&(1U<<n)));
  assert(m->windows[n].active&&!m->windows[n].minimized);seen|=1U<<n;
 }
 if(m->focus){const struct fxw_window *w=fxw_view(m,m->focus);assert(w&&!w->minimized);assert(m->count&&m->focus==(((fxw_handle)m->windows[m->z[m->count-1]].generation<<16)|(m->z[m->count-1]+1U)));}
 else assert(!m->count);
 if(m->damage.w){assert(m->damage.x>=0&&m->damage.y>=0&&m->damage.h>0);assert(m->damage.x<=m->width-m->damage.w&&m->damage.y<=m->height-m->damage.h);}
 for(i=0;i<(unsigned)m->height;++i)for(j=0;j<(unsigned)m->width;++j){
  fxw_handle hit=fxw_hit(m,(int32_t)j,(int32_t)i);
  if(hit){const struct fxw_window *w=fxw_view(m,hit);assert(w&&!w->minimized);}
 }
}
int main(void)
{
 struct fxw_manager *m=&manager;struct fxw_rect d,r;fxw_handle a,b,c,order[8],old[8];unsigned i,seed=0x778899U;
 char long_title[FXW_TITLE_BYTES+1];
 assert(fxw_initialize(m,0,32)==FXW_INVALID&&!fxw_open(m,(struct fxw_rect){0,0,2,2},"x",0));
 assert(fxw_initialize(m,96,32)==FXW_OK&&fxw_take_damage(m,&d)==1&&d.w==96&&d.h==32);
 assert(fxw_take_damage(m,&d)==0&&fxw_take_damage(m,0)==FXW_INVALID);
 r=(struct fxw_rect){INT32_MIN,0,INT32_MAX,10};assert(!fxw_clip(m,&r)&&r.w==0);
 r=(struct fxw_rect){-5,-7,INT32_MAX,INT32_MAX};assert(fxw_clip(m,&r)&&r.x==0&&r.y==0&&r.w==96&&r.h==32);
 r=(struct fxw_rect){95,31,INT32_MAX,INT32_MAX};assert(fxw_clip(m,&r)&&r.w==1&&r.h==1);
 r=(struct fxw_rect){1,1,0,2};assert(!fxw_clip(m,&r));
 memset(long_title,'x',sizeof long_title);long_title[sizeof long_title-1]=0;
 assert(!fxw_open(m,(struct fxw_rect){0,0,10,10},long_title,0));
 assert(!fxw_open(m,(struct fxw_rect){0,0,INT32_MAX,10},"x",0));
 a=fxw_open(m,(struct fxw_rect){2,3,30,12},"Terminal one",17);assert(a&&m->focus==a&&fxw_view(m,a)->client==17);
 b=fxw_open(m,(struct fxw_rect){12,8,30,12},"Terminal two",18);assert(b&&m->focus==b);
 assert(fxw_hit(m,12,8)==b&&fxw_hit(m,2,3)==a&&!fxw_hit(m,0,0)&&!fxw_hit(m,96,5));
 assert(fxw_order(m,order,8)==2&&order[0]==a&&order[1]==b);
 assert(fxw_focus(m,a)==0&&fxw_hit(m,12,8)==a&&m->focus==a);
 assert(fxw_take_damage(m,&d)==1&&d.x==2&&d.y==3&&d.w==40&&d.h==17);
 assert(fxw_focus(m,a)==0&&fxw_take_damage(m,&d)==0);
 assert(fxw_order(m,order,8)==2&&order[0]==b&&order[1]==a);
 assert(fxw_move(m,a,INT32_MAX,INT32_MIN)==0&&fxw_view(m,a)->rect.x==66&&fxw_view(m,a)->rect.y==0);
 assert(fxw_take_damage(m,&d)==1&&d.x==2&&d.y==0&&d.w==94&&d.h==15);
 assert(fxw_minimize(m,a)==0&&m->focus==b&&fxw_order(m,order,8)==1&&order[0]==b);
 assert(fxw_focus(m,a)==FXW_INVALID&&fxw_minimize(m,a)==0);
 assert(fxw_take_damage(m,&d)==1);assert(fxw_move(m,a,1,1)==0&&fxw_take_damage(m,&d)==0);
 assert(fxw_title(m,a,"Renamed")==0&&fxw_take_damage(m,&d)==0);
 assert(fxw_title(m,a,fxw_view(m,a)->title)==0&&!strcmp(fxw_view(m,a)->title,"Renamed"));
 assert(fxw_restore(m,a)==0&&m->focus==a&&fxw_hit(m,2,2)==a);
 assert(fxw_close(m,a)==0&&!fxw_view(m,a)&&m->focus==b);
 assert(fxw_close(m,a)==FXW_INVALID&&fxw_move(m,a,0,0)==FXW_INVALID&&fxw_restore(m,a)==FXW_INVALID);
 c=fxw_open(m,(struct fxw_rect){INT32_MIN,INT32_MAX,100,40},"Full",0);
 assert(c&&c!=a&&fxw_view(m,c)->rect.x==0&&fxw_view(m,c)->rect.y==0&&fxw_view(m,c)->rect.w==96&&fxw_view(m,c)->rect.h==32);
 invariant(m);
 fxw_initialize(m,96,32);
 for(i=0;i<8;++i){old[i]=fxw_open(m,(struct fxw_rect){(int32_t)i,(int32_t)i,10,10},"window",i);assert(old[i]);}
 assert(!fxw_open(m,(struct fxw_rect){1,1,10,10},"overflow",0));
 assert(fxw_minimize(m,old[7])==0&&!fxw_open(m,(struct fxw_rect){1,1,10,10},"still full",0));
 for(i=0;i<8;++i)assert(fxw_close(m,old[i])==0);
 assert(!m->focus&&!m->count);
 m->windows[0].generation=65535;a=fxw_open(m,(struct fxw_rect){1,1,10,10},"last generation",0);
 assert((a&65535U)==1&&fxw_close(m,a)==0&&m->windows[0].retired);
 b=fxw_open(m,(struct fxw_rect){1,1,10,10},"next slot",0);assert((b&65535U)==2&&!fxw_view(m,a));
 fxw_initialize(m,32,16);memset(old,0,sizeof old);
 for(i=0;i<3000;++i){unsigned slot,op;fxw_handle h;
  seed=seed*1664525U+1013904223U;slot=(seed>>16)%8;op=(seed>>24)%7;h=old[slot];
  switch(op){
  case 0:if(!fxw_view(m,h))old[slot]=fxw_open(m,(struct fxw_rect){(int32_t)(seed&63U)-16,(int32_t)((seed>>6)&31U)-8,1+(int32_t)((seed>>11)&31U),1+(int32_t)((seed>>18)&15U)},"random",slot);break;
  case 1:(void)fxw_close(m,h);break;
  case 2:(void)fxw_minimize(m,h);break;
  case 3:(void)fxw_restore(m,h);break;
  case 4:(void)fxw_focus(m,h);break;
  case 5:(void)fxw_move(m,h,(seed&1U)?INT32_MIN:INT32_MAX,(int32_t)(seed%40U)-10);break;
  case 6:(void)fxw_take_damage(m,&d);break;
  }
  invariant(m);
 }
 printf("PASS FX window lifecycle, z-order, focus, clipping, damage, stale handles and bounded state; manager=%lu bytes\n",(unsigned long)sizeof *m);
 return 0;
}
