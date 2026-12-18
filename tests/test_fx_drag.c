/* SPDX-License-Identifier: MIT */
#include "../userland/fx-window/drag.h"
#include "../userland/fx-window/layout.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static struct fxw_manager manager;
static fxw_handle prepare(struct fxdrag_state *d)
{
 struct fxw_rect damage;fxw_handle h;
 memset(d,0,sizeof *d);assert(fxw_initialize(&manager,512,492)==FXW_OK);
 h=fxw_open(&manager,(struct fxw_rect){14,96,484,344},"terminal",1);assert(h);
 assert(fxw_take_damage(&manager,&damage)==1);return h;
}
static int32_t expected(int32_t mouse,int32_t offset,int32_t limit)
{
 int64_t value=(int64_t)mouse-offset;
 if(value<0)return 0;if(value>limit)return limit;return (int32_t)value;
}
int main(void)
{
 static const int32_t coords[]={INT_MIN,INT_MIN+1,-32768,-1,0,1,15,16,17,100,511,512,32767,INT_MAX-1,INT_MAX};
 struct fxdrag_state d;struct fxw_manager before,reference;struct fxw_rect damage;fxw_handle h,other;unsigned x,y;
 h=prepare(&d);before=manager;
 assert(!fxdrag_begin(0,&manager,h,30,106));
 assert(!fxdrag_begin(&d,0,h,30,106)&&!d.active);
 assert(!fxdrag_begin(&d,&manager,h,INT_MIN,INT_MAX)&&!d.active);
 assert(!fxdrag_begin(&d,&manager,h,15,97)&&!d.active); /* border */
 assert(!fxdrag_begin(&d,&manager,h,30,120)&&!d.active); /* client */
 assert(!fxdrag_begin(&d,&manager,h,480,104)&&!d.active); /* close */
 assert(!memcmp(&manager,&before,sizeof manager));
 assert(fxdrag_begin(&d,&manager,h,30,106)&&d.active&&d.window==h&&d.offset_x==16&&d.offset_y==10);
 assert(!memcmp(&manager,&before,sizeof manager));
 for(x=0;x<sizeof coords/sizeof *coords;++x)for(y=0;y<sizeof coords/sizeof *coords;++y){
  assert(fxdrag_motion(&d,&manager,coords[x],coords[y])&&d.active);
  assert(d.preview.x==expected(coords[x],16,28)&&d.preview.y==expected(coords[y],10,148));
  assert(d.preview.w==484&&d.preview.h==344);
  assert(!memcmp(&manager,&before,sizeof manager));
 }
 assert(fxdrag_motion(&d,&manager,33,115));reference=manager;
 assert(fxw_move(&reference,h,17,105)==FXW_OK);
 assert(fxdrag_finish(&d,&manager,1)&&!d.active);
 assert(!memcmp(&manager,&reference,sizeof manager));
 before=manager;assert(!fxdrag_finish(&d,&manager,1));assert(!memcmp(&manager,&before,sizeof manager));
 assert(fxw_take_damage(&manager,&damage)==1);
 /* No-op commit succeeds but does not dirty or raise the window. */
 before=manager;assert(fxdrag_begin(&d,&manager,h,33,115));
 assert(fxdrag_motion(&d,&manager,33,115)&&fxdrag_finish(&d,&manager,1));
 assert(!memcmp(&manager,&before,sizeof manager));
 /* Cancel retains the preview for the caller's outline erasure. */
 assert(fxdrag_begin(&d,&manager,h,33,115));assert(fxdrag_motion(&d,&manager,INT_MAX,INT_MIN));
 assert(!fxdrag_finish(&d,&manager,0)&&!d.active&&d.preview.x==28&&d.preview.y==0);
 assert(!memcmp(&manager,&before,sizeof manager));
 /* Focus changes never move the old window; motion cancels safely. */
 assert(fxdrag_begin(&d,&manager,h,33,115));
 other=fxw_open(&manager,(struct fxw_rect){10,10,100,60},"other",2);assert(other);
 before=manager;assert(!fxdrag_motion(&d,&manager,200,200)&&!d.active);
 assert(!fxdrag_finish(&d,&manager,1)&&!memcmp(&manager,&before,sizeof manager));
 assert(!fxdrag_begin(&d,&manager,h,33,115));
 assert(fxw_focus(&manager,h)==FXW_OK&&fxdrag_begin(&d,&manager,h,33,115));
 assert(fxw_focus(&manager,other)==FXW_OK);before=manager;
 assert(!fxdrag_finish(&d,&manager,1)&&!d.active&&!memcmp(&manager,&before,sizeof manager));
 /* Minimize/stale generation invalidation is checked both at motion and commit. */
 h=prepare(&d);assert(fxdrag_begin(&d,&manager,h,30,106));
 assert(fxw_minimize(&manager,h)==FXW_OK);before=manager;
 assert(!fxdrag_motion(&d,&manager,40,120)&&!d.active&&!memcmp(&manager,&before,sizeof manager));
 assert(!fxdrag_begin(&d,&manager,h,30,106));
 assert(fxw_restore(&manager,h)==FXW_OK&&fxdrag_begin(&d,&manager,h,30,106));
 assert(fxw_minimize(&manager,h)==FXW_OK);before=manager;
 assert(!fxdrag_finish(&d,&manager,1)&&!d.active&&!memcmp(&manager,&before,sizeof manager));
 h=prepare(&d);assert(fxdrag_begin(&d,&manager,h,30,106));assert(fxw_close(&manager,h)==FXW_OK);
 other=fxw_open(&manager,(struct fxw_rect){14,96,484,344},"replacement",1);assert(other&&other!=h);
 before=manager;assert(!fxdrag_motion(&d,&manager,60,130)&&!d.active&&!memcmp(&manager,&before,sizeof manager));
 assert(!fxdrag_begin(&d,&manager,h,30,106));
 assert(fxdrag_begin(&d,&manager,other,30,106));assert(fxw_close(&manager,other)==FXW_OK);before=manager;
 assert(!fxdrag_finish(&d,&manager,1)&&!d.active&&!memcmp(&manager,&before,sizeof manager));
 /* A full-workspace window has a zero movement range on both axes. */
 assert(fxw_initialize(&manager,512,492)==FXW_OK);
 h=fxw_open(&manager,(struct fxw_rect){0,0,512,492},"full",1);assert(h);
 assert(fxw_take_damage(&manager,&damage)==1);before=manager;
 assert(fxdrag_begin(&d,&manager,h,16,10)&&fxdrag_motion(&d,&manager,INT_MAX,INT_MIN));
 assert(!d.preview.x&&!d.preview.y&&fxdrag_finish(&d,&manager,1));
 assert(!memcmp(&manager,&before,sizeof manager));
 assert(!fxdrag_motion(0,&manager,0,0)&&!fxdrag_finish(0,&manager,1));
 puts("PASS outline drag pure preview, extreme coordinates, clamp, commit-once, cancel, no-op, focus/minimize/stale handles");
 return 0;
}
