/* SPDX-License-Identifier: MIT */
#include "draw.h"
#include <string.h>
static void cell(struct fxd_display *d,int x,int y,unsigned glyph,unsigned attr,unsigned wide)
{
 struct fxd_cell *c;
 if(x<0 || y<0 || x>=FXP_COLS || y>=FXP_ROWS) return;
 c=&d->next[y*FXP_COLS+x];
 c->glyph=(uint16_t)glyph; c->attr=(uint8_t)attr; c->wide=(uint8_t)wide;
}
static void text(struct fxd_display *d,int x,int y,int width,const char *s,unsigned attr)
{
 int i;
 for(i=0;i<width && s[i];++i) {
  unsigned char c=(unsigned char)s[i];
  cell(d,x+i,y,c>=32 && c<127?c:'?',attr,0);
 }
}
static unsigned attribute(unsigned color)
{
 /* IOCS has cyan/yellow/white rather than ANSI's eight distinct colors. */
 static const unsigned char map[8]={0,2,1,2,1,3,1,3};
 unsigned fg=map[color&7U],bg=map[(color>>4)&7U];
 return fg|((color&8U)?4U:0U)|(bg?8U:0U);
}
void fxd_initialize(struct fxd_display *d) { if(d) memset(d,0,sizeof(*d)); }
void fxd_invalidate(struct fxd_display *d) { if(d) d->valid=0; }
static void window(struct fxd_display *d,const struct fxw_manager *m,
 const struct fx_system *system,fxw_handle h)
{
 const struct fxw_window *w=fxw_view(m,h);
 const struct fx_terminal *t;
 int x,y,left,top,right,bottom;
 unsigned border;
 if(!w) return;
 left=w->rect.x; top=w->rect.y;
 right=left+w->rect.w-1; bottom=top+w->rect.h-1;
 border=m->focus==h?15U:3U;
 for(y=top;y<=bottom;++y) for(x=left;x<=right;++x) {
  unsigned c=' ',a=3;
  if(y==top || y==bottom) { c='-'; a=border; }
  if(x==left || x==right) { c='|'; a=border; }
  if((y==top || y==bottom) && (x==left || x==right)) c='+';
  cell(d,x,y,c,a,0);
 }
 if(w->rect.w>8) {
  text(d,left+2,top,w->rect.w-10,w->title,border);
  text(d,right-6,top,6,"[-][X]",border);
 }
 t=fx_view(system,w->client);
 if(!t) return;
 for(y=0;y<t->rows && y<w->rect.h-2;++y)
  for(x=0;x<t->cols && x<w->rect.w-2;++x) {
   const struct fx_cell *c=&t->cells[y*FX_MAX_COLS+x];
   unsigned a=attribute(c->color);
   if(t->cursor && m->focus==h && y==t->y &&
      (x==t->x || (c->wide==FX_WIDE_TAIL && x==t->x+1))) a^=8;
   if(c->wide==FX_WIDE_LEAD && (x+1>=t->cols || x+1>=w->rect.w-2))
    cell(d,left+1+x,top+1+y,' ',a,0);
   else cell(d,left+1+x,top+1+y,c->glyph?c->glyph:' ',a,c->wide);
  }
}
static int equal(const struct fxd_cell *a,const struct fxd_cell *b)
{ return a->glyph==b->glyph && a->attr==b->attr && a->wide==b->wide; }
unsigned fxd_render(struct fxd_display *d,const struct fxw_manager *m,const struct fx_system *s)
{
 fxw_handle order[FXW_MAX_WINDOWS];
 unsigned count,i,runs=0;
 int x,y;
 if(!d || !m || !s) return 0;
 for(y=0;y<FXP_ROWS;++y) for(x=0;x<FXP_COLS;++x)
  cell(d,x,y,' ',y==0 || y==FXP_ROWS-1?11U:1U,0);
 text(d,1,0,94,"FX-WINDOW | F2 terminal | F3 next | F4 minimize | F10 exit",11);
 text(d,2,3,12,"+--------+",3);
 text(d,2,4,12,"|  >_    |",3);
 text(d,2,5,12,"+--------+",3);
 text(d,3,6,12,"Terminal",3);
 text(d,1,FXP_ROWS-1,94,"F2: terminal | F3: next | F4: minimize | title: drag | [X]: close | F10: exit",11);
 count=fxw_order(m,order,FXW_MAX_WINDOWS);
 for(i=0;i<count;++i) window(d,m,s,order[i]);
 /* Occlusion can expose half a Shift-JIS glyph. Never send an orphan byte. */
 for(y=0;y<FXP_ROWS;++y) for(x=0;x<FXP_COLS;++x) {
  struct fxd_cell *c=&d->next[y*FXP_COLS+x];
  if(c->wide==FX_WIDE_LEAD) {
   if(x==FXP_COLS-1 || c[1].wide!=FX_WIDE_TAIL || c[1].glyph!=c->glyph || c[1].attr!=c->attr)
    { c->glyph=' '; c->wide=0; }
  } else if(c->wide==FX_WIDE_TAIL) {
   if(!x || c[-1].wide!=FX_WIDE_LEAD || c[-1].glyph!=c->glyph || c[-1].attr!=c->attr)
    { c->glyph=' '; c->wide=0; }
  }
 }
 /* Whole changed attribute runs also repair either half of an old wide glyph. */
 for(y=0;y<FXP_ROWS;++y) {
  x=0;
  while(x<FXP_COLS) {
   int start=x,end=x,changed=0,n=0,j;
   unsigned attr=d->next[y*FXP_COLS+x].attr;
   char buffer[FXP_COLS*2+1];
   while(end<FXP_COLS && d->next[y*FXP_COLS+end].attr==attr) ++end;
   for(j=start;j<end;++j) if(!d->valid || !equal(&d->next[y*FXP_COLS+j],&d->previous[y*FXP_COLS+j])) changed=1;
   if(changed) {
    for(j=start;j<end;++j) {
     const struct fxd_cell *c=&d->next[y*FXP_COLS+j];
     if(c->wide==FX_WIDE_TAIL) continue;
     if(c->wide==FX_WIDE_LEAD) buffer[n++]=(char)(c->glyph>>8);
     buffer[n++]=(char)c->glyph;
    }
    buffer[n]=0;
    if(!runs) fxp_begin_draw();
    fxp_putrun((unsigned)start,(unsigned)y,(unsigned)(end-start),attr,buffer);
    ++runs;
   }
   x=end;
  }
 }
 if(runs) fxp_end_draw();
 memcpy(d->previous,d->next,sizeof(d->next)); d->valid=1;
 return runs;
}

/* Bounded status composition; never split a wide glyph at the cell edge. */
static unsigned status_copy(char *out,const unsigned char *in,unsigned cells,unsigned *bytes)
{
 unsigned used=0,n=0;
 while(*in && used<cells){
  unsigned c=*in,wide=(c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);
  if(wide){if(!in[1]||used+2>cells)break;out[n++]=(char)*in++;out[n++]=(char)*in++;used+=2;}
  else{out[n++]=(char)*in++;++used;}
 }
 while(used++<cells)out[n++]=' ';
 *bytes=n;return n;
}
void fxd_status_line(char out[FXP_COLS*2+1],const char *status,const unsigned char *preedit,int mode)
{
 unsigned n=0,part;
 if(mode<0){status_copy(out,(const unsigned char *)status,FXP_COLS,&n);out[n]=0;return;}
 status_copy(out,(const unsigned char *)status,48,&n);
 status_copy(out+n,(const unsigned char *)(mode?" IME ON  ":" IME OFF "),9,&part);n+=part;
 status_copy(out+n,preedit,FXP_COLS-57,&part);n+=part;out[n]=0;
}
