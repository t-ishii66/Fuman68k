/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include "../userland/fx-window/layout.h"
int main(void)
{
 struct fxl_parts p;struct fxw_rect r={14,40,FXL_TERMINAL_WIDTH,FXL_TERMINAL_HEIGHT};
 int x,y;
 assert(fxl_layout(r,&p));assert(p.client.x==16&&p.client.y==62);
 assert(p.client.w==480&&p.client.h==384&&r.w==484&&r.h==408);
 assert(fxl_hit(r,16,62)==FXL_CLIENT&&fxl_hit(r,495,445)==FXL_CLIENT);
 assert(fxl_hit(r,496,62)==FXL_BORDER_HIT&&fxl_hit(r,16,446)==FXL_BORDER_HIT);
 assert(fxl_hit(r,p.close.x,p.close.y)==FXL_CLOSE);
 assert(fxl_hit(r,p.close.x+15,p.close.y+15)==FXL_CLOSE);
 assert(fxl_hit(r,p.close.x+16,p.close.y)==FXL_TITLE);
 assert(fxl_hit(r,p.minimize.x,p.minimize.y)==FXL_MINIMIZE);
 assert(fxl_hit(r,16,42)==FXL_TITLE&&fxl_hit(r,14,40)==FXL_BORDER_HIT);
 assert(fxl_hit(r,498,40)==FXL_NONE&&fxl_hit(r,14,448)==FXL_NONE);
 assert(fxl_contains(fxl_icon(),16,32)&&fxl_contains(fxl_icon(),63,79));
 assert(!fxl_contains(fxl_icon(),64,79));
 {struct fxw_rect icon=fxl_files_icon(),hit=fxl_icon_target(icon);
  assert(fxl_contains(hit,icon.x+4,icon.y+50));
  assert(fxl_contains(hit,icon.x+43,icon.y+65));
  assert(!fxl_contains(hit,hit.x+hit.w,hit.y));
  assert(!fxl_contains(hit,hit.x,hit.y+hit.h));
  struct fxw_rect client={222,92,480,320};
  for(unsigned i=0;i<FXL_FILES_BUTTONS;++i){
   struct fxw_rect b=fxl_files_button(client,i);
   assert(b.x>=client.x&&b.y>=client.y&&b.x+b.w<=client.x+client.w);
   assert(fxl_files_button_hit(client,b.x,b.y)==(int)i);
   assert(fxl_files_button_hit(client,b.x+b.w-1,b.y+b.h-1)==(int)i);
   assert(fxl_files_button_hit(client,b.x+b.w,b.y)!=(int)i);
  }
  assert(fxl_files_button_hit(client,client.x,client.y)==-1);
  assert(!fxl_files_button(client,FXL_FILES_BUTTONS).w);
 }
 {struct fxw_rect status=fxl_status();
  assert(status.x==0&&status.y==FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT);
  assert(status.w==FXL_SCREEN_WIDTH&&status.h==FXL_STATUS_HEIGHT);
  assert(fxl_contains(status,0,status.y));
  assert(fxl_contains(status,FXL_SCREEN_WIDTH-1,FXL_SCREEN_HEIGHT-1));
  assert(!fxl_contains(status,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT-1));
  assert(!fxl_contains(status,FXL_SCREEN_WIDTH-1,FXL_SCREEN_HEIGHT));
  assert(!fxl_contains(status,0,status.y-1));
 }
 for(y=-2;y<FXL_SCREEN_HEIGHT+2;++y)for(x=-2;x<FXL_SCREEN_WIDTH+2;++x){
  enum fxl_hit hit=fxl_hit(r,x,y);
  assert((hit!=FXL_NONE)==fxl_contains(r,x,y));
 }
 assert(!fxl_layout((struct fxw_rect){INT_MAX,INT_MIN,INT_MAX,INT_MAX},&p));
 assert(p.outer.w==0&&p.client.h==0);
 assert(!fxl_layout((struct fxw_rect){0,0,43,25},&p));
 assert(!fxl_layout((struct fxw_rect){0,0,44,24},&p));
 assert(fxl_layout((struct fxw_rect){-32767,-32767,32767,32767},&p));
 assert(fxl_layout((struct fxw_rect){32767,32767,32767,32767},&p));
 assert(fxl_contains(p.client,p.client.x,p.client.y));
 assert(fxl_hit((struct fxw_rect){32767,32767,32767,32767},32769,32789)==FXL_CLIENT);
 assert(fxl_hit(r,INT_MIN,INT_MAX)==FXL_NONE);
 assert(!fxl_layout(r,0));
 puts("PASS FX pixel layout geometry, hit regions, half-open edges, clipping bounds and overflow");return 0;
}
