/* SPDX-License-Identifier: MIT
 * Pixel desktop painter. No full-screen terminal-cell scan or framebuffer copy.
 * The platform owns clipping, runtime fonts and physical graphics operations. */
#include "draw.h"
#include "platform.h"
#include <string.h>
static int intersect(struct fxw_rect a,struct fxw_rect b,struct fxw_rect *out)
{
 int32_t right,bottom;
 if(a.w<=0 || a.h<=0 || b.w<=0 || b.h<=0)return 0;
 /* Public damage inputs may contain arbitrary signed coordinates. */
 { int64_t ar=(int64_t)a.x+a.w,ab=(int64_t)a.y+a.h;
   int64_t br=(int64_t)b.x+b.w,bb=(int64_t)b.y+b.h;
   int64_t r=ar<br?ar:br,bot=ab<bb?ab:bb;
   int32_t x=a.x>b.x?a.x:b.x,y=a.y>b.y?a.y:b.y;
   if(r<=x || bot<=y)return 0;
   /* Every caller clips against bounded screen/damage rectangles. */
   right=(int32_t)r;bottom=(int32_t)bot;
   *out=(struct fxw_rect){x,y,right-x,bottom-y};
 }
 return 1;
}
void fxd_initialize(struct fxd_display *d)
{if(d)memset(d,0,sizeof(*d));}
void fxd_invalidate(struct fxd_display *d)
{if(d)d->valid=0;}
void fxd_damage(struct fxd_display *d,const struct fxw_rect *rectangle)
{
 struct fxw_rect r;int right,bottom;
 const struct fxw_rect screen={0,0,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT};
 if(!d || !rectangle || !intersect(*rectangle,screen,&r))return;
 if(!d->damage.w){d->damage=r;return;}
 right=d->damage.x+d->damage.w;bottom=d->damage.y+d->damage.h;
 if(right<r.x+r.w)right=r.x+r.w;
 if(bottom<r.y+r.h)bottom=r.y+r.h;
 if(d->damage.x>r.x)d->damage.x=r.x;
 if(d->damage.y>r.y)d->damage.y=r.y;
 d->damage.w=right-d->damage.x;d->damage.h=bottom-d->damage.y;
}
void fxd_terminal_damage(struct fxd_display *d,const struct fxw_manager *m,fx_handle terminal,const struct fx_damage *td)
{
 fxw_handle order[FXW_MAX_WINDOWS];unsigned i,n;
 if(!d || !m || !td || !td->w || !td->h)return;
 n=fxw_order(m,order,FXW_MAX_WINDOWS);
 for(i=0;i<n;++i){
  const struct fxw_window *w=fxw_view(m,order[i]);struct fxl_parts p;struct fxw_rect r;
  if(!w || w->client!=terminal || !fxl_layout(w->rect,&p))continue;
  r=(struct fxw_rect){p.client.x+td->x*FXL_CELL_WIDTH,p.client.y+td->y*FXL_CELL_HEIGHT,
                     td->w*FXL_CELL_WIDTH,td->h*FXL_CELL_HEIGHT};
  if(intersect(r,p.client,&r))fxd_damage(d,&r);
 }
}
static unsigned status_copy(char *out,const unsigned char *in,unsigned cells)
{
 unsigned used=0,n=0;
 while(in && *in && used<cells){
  unsigned c=*in,wide=(c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);
  if(wide){if(!in[1] || used+2>cells)break;out[n++]=(char)*in++;out[n++]=(char)*in++;used+=2;}
  else{out[n++]=(char)*in++;++used;}
 }
 while(used++<cells)out[n++]=' ';
 return n;
}
void fxd_status(struct fxd_display *d,const char *status,const unsigned char *preedit,int mode)
{
 char buffer[FXD_STATUS_CELLS*2+1];unsigned n;
 struct fxw_rect r=fxl_status();
 if(!d)return;
 if(mode<0)n=status_copy(buffer,(const unsigned char *)status,FXD_STATUS_CELLS);
 else{
  n=status_copy(buffer,(const unsigned char *)status,32);
  n+=status_copy(buffer+n,(const unsigned char *)(mode?" IME ON  ":" IME OFF "),9);
  n+=status_copy(buffer+n,preedit,FXD_STATUS_CELLS-41);
 }
 buffer[n]=0;
 if(strcmp(buffer,d->status)){memcpy(d->status,buffer,n+1);fxd_damage(d,&r);}
}
static void fill(struct fxd_display *d,struct fxw_rect clip,int x,int y,int w,int h,unsigned color)
{
 struct fxw_rect r;
 if(intersect((struct fxw_rect){x,y,w,h},clip,&r)){
  fxp_fill(r.x,r.y,r.w,r.h,color);++d->calls;
 }
}
static void glyph(struct fxd_display *d,struct fxw_rect clip,int x,int y,unsigned code,unsigned fg,unsigned bg,int wide)
{
 struct fxw_rect r;
 if(intersect((struct fxw_rect){x,y,wide?16:8,16},clip,&r)){
  fxp_glyph(x,y,(uint16_t)code,fg,bg,wide);++d->calls;
 }
}
static void text(struct fxd_display *d,struct fxw_rect clip,int x,int y,int width,const char *s,unsigned fg,unsigned bg)
{
 int used=0;
 if(!s)return;
 while(*s && used<width){
  unsigned c=(unsigned char)*s++,code=c;int wide=(c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);
  if(wide){if(!*s || used+2>width)break;code=(c<<8)|(unsigned char)*s++;}
  glyph(d,clip,x+used*8,y,code,fg,bg,wide);used+=wide?2:1;
 }
}
static void bevel(struct fxd_display *d,struct fxw_rect clip,struct fxw_rect r,unsigned face)
{
 fill(d,clip,r.x,r.y,r.w,r.h,face);
 fill(d,clip,r.x,r.y,r.w,2,15);fill(d,clip,r.x,r.y,2,r.h,15);
 fill(d,clip,r.x,r.y+r.h-2,r.w,2,8);fill(d,clip,r.x+r.w-2,r.y,2,r.h,8);
}
static void desktop(struct fxd_display *d,struct fxw_rect clip)
{
 struct fxw_rect icon=fxl_icon(),status=fxl_status();
 fill(d,clip,clip.x,clip.y,clip.w,clip.h,4);
 fill(d,clip,0,0,FXL_SCREEN_WIDTH,24,1);
 text(d,clip,12,4,62,"FX-WINDOW",15,1);
 /* Original geometric terminal icon: monitor, screen and stand. */
 bevel(d,clip,(struct fxw_rect){icon.x+3,icon.y+3,42,32},7);
 fill(d,clip,icon.x+7,icon.y+7,34,23,0);
 fill(d,clip,icon.x+11,icon.y+12,2,2,10);
 fill(d,clip,icon.x+13,icon.y+14,2,2,10);
 fill(d,clip,icon.x+11,icon.y+16,2,2,10);
 fill(d,clip,icon.x+20,icon.y+19,10,2,10);
 fill(d,clip,icon.x+20,icon.y+35,8,6,7);
 fill(d,clip,icon.x+12,icon.y+41,24,3,15);
 text(d,clip,icon.x-8,icon.y+50,8,"Terminal",15,4);
 fill(d,clip,status.x,status.y,status.w,status.h,7);
 fill(d,clip,status.x,status.y,status.w,1,15);
 text(d,clip,status.x,status.y+2,FXD_STATUS_CELLS,d->status,0,7);
}
static void button(struct fxd_display *d,struct fxw_rect clip,struct fxw_rect r,int close)
{
 int i;bevel(d,clip,r,7);
 if(close)for(i=4;i<12;++i){
  fill(d,clip,r.x+i,r.y+i,1,1,0);fill(d,clip,r.x+15-i,r.y+i,1,1,0);
 }else fill(d,clip,r.x+4,r.y+10,8,2,0);
}
static void paint_window(struct fxd_display *d,struct fxw_rect damage,const struct fxw_manager *m,const struct fx_system *s,fxw_handle handle)
{
 const struct fxw_window *w=fxw_view(m,handle);const struct fx_terminal *t;
 struct fxl_parts p;struct fxw_rect clip,client_clip;
 const struct fxw_rect workspace={0,0,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT};
 int x,y,x0,x1,y0,y1,cols,rows;unsigned title_color;
 if(!w || !fxl_layout(w->rect,&p) || !intersect(p.outer,damage,&clip) || !intersect(clip,workspace,&clip))return;
 fxp_clip(clip.x,clip.y,clip.w,clip.h);
 bevel(d,clip,p.outer,7);
 title_color=m->focus==handle?1U:8U;
 fill(d,clip,p.title.x,p.title.y,p.title.w,p.title.h,title_color);
 text(d,clip,p.title.x+4,p.title.y+2,(p.minimize.x-p.title.x-8)/8,w->title,15,title_color);
 button(d,clip,p.minimize,0);button(d,clip,p.close,1);
 fill(d,clip,p.client.x,p.client.y,p.client.w,p.client.h,0);
 t=fx_view(s,w->client);
 if(!t || !intersect(p.client,clip,&client_clip))return;
 /* Only rows/cells intersecting damage are visited. One preceding lead cell
  * is sufficient when the first visible cell is a Shift-JIS trailing half. */
 fxp_clip(client_clip.x,client_clip.y,client_clip.w,client_clip.h);
 cols=p.client.w/8;if(cols>t->cols)cols=t->cols;
 rows=p.client.h/16;if(rows>t->rows)rows=t->rows;
 x0=(client_clip.x-p.client.x)/8;x1=(client_clip.x+client_clip.w-p.client.x+7)/8;
 y0=(client_clip.y-p.client.y)/16;y1=(client_clip.y+client_clip.h-p.client.y+15)/16;
 if(x1>cols)x1=cols;
 if(y1>rows)y1=rows;
 for(y=y0;y<y1;++y){
  int first=x0;
  if(first>0 && first<cols && t->cells[y*FX_MAX_COLS+first].wide==FX_WIDE_TAIL)--first;
  for(x=first;x<x1;++x){
   const struct fx_cell *c=&t->cells[y*FX_MAX_COLS+x];unsigned code=c->glyph?c->glyph:' ';
   int wide=c->wide==FX_WIDE_LEAD;
   if(c->wide==FX_WIDE_TAIL)continue;
   if(wide && (x+1>=cols || c[1].wide!=FX_WIDE_TAIL || c[1].glyph!=c->glyph)){wide=0;code='?';}
   /* The clipped client background was already cleared above. Most shell
    * cells are blank: do not clear their sixteen scanlines a second time. */
   if(!wide&&code==' '&&!(c->color>>4))continue;
   glyph(d,client_clip,p.client.x+x*8,p.client.y+y*16,code,c->color&15U,(c->color>>4)&15U,wide);
  }
 }
 if(m->focus==handle && t->cursor && t->x<cols && t->y<rows){
  const struct fx_cell *c=&t->cells[t->y*FX_MAX_COLS+t->x];
  fill(d,client_clip,p.client.x+t->x*8,p.client.y+t->y*16+14,c->wide==FX_WIDE_LEAD?16:8,2,15);
 }
}
unsigned fxd_render(struct fxd_display *d,const struct fxw_manager *m,const struct fx_system *s)
{
 struct fxw_rect clip;fxw_handle order[FXW_MAX_WINDOWS];unsigned i,n;
 if(!d || !m || !s)return 0;
 if(!d->valid){const struct fxw_rect all={0,0,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT};fxd_damage(d,&all);}
 if(!d->damage.w)return 0;
 clip=d->damage;d->calls=0;fxp_begin_draw();fxp_clip(clip.x,clip.y,clip.w,clip.h);
 desktop(d,clip);n=fxw_order(m,order,FXW_MAX_WINDOWS);
 for(i=0;i<n;++i)paint_window(d,clip,m,s,order[i]);
 fxp_end_draw();d->valid=1;memset(&d->damage,0,sizeof(d->damage));return d->calls;
}
