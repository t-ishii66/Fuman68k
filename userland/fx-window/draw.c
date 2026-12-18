/* SPDX-License-Identifier: MIT
 * Pixel desktop painter. No full-screen terminal-cell scan or framebuffer copy.
 * The platform owns clipping, runtime fonts and physical graphics operations. */
#include "draw.h"
#include "platform.h"
#include <string.h>
static int intersect(const struct fxw_rect *a,const struct fxw_rect *b,struct fxw_rect *out)
{
 int32_t x,y;uint32_t offset,w,h,remain;
 if(a->w<=0 || a->h<=0 || b->w<=0 || b->h<=0)return 0;
 /* Compare starts, then subtract unsigned distances rather than forming
  * endpoints. Even INT32_MIN..INT32_MAX inputs need no 64-bit arithmetic.
  * A surviving distance is smaller than a positive, representable extent. */
 x=a->x>b->x?a->x:b->x;y=a->y>b->y?a->y:b->y;
 offset=(uint32_t)x-(uint32_t)a->x;if(offset>=(uint32_t)a->w)return 0;
 w=(uint32_t)a->w-offset;
 offset=(uint32_t)x-(uint32_t)b->x;if(offset>=(uint32_t)b->w)return 0;
 remain=(uint32_t)b->w-offset;if(w>remain)w=remain;
 offset=(uint32_t)y-(uint32_t)a->y;if(offset>=(uint32_t)a->h)return 0;
 h=(uint32_t)a->h-offset;
 offset=(uint32_t)y-(uint32_t)b->y;if(offset>=(uint32_t)b->h)return 0;
 remain=(uint32_t)b->h-offset;if(h>remain)h=remain;
 *out=(struct fxw_rect){x,y,(int32_t)w,(int32_t)h};return 1;
}
void fxd_initialize(struct fxd_display *d)
{if(d)memset(d,0,sizeof(*d));}
void fxd_invalidate(struct fxd_display *d)
{if(d){d->valid=0;d->cache_valid=0;}}
void fxd_browser(struct fxd_display *d,fx_handle h)
{if(d&&d->browser_terminal!=h){d->browser_terminal=h;fxd_invalidate(d);}}
void fxd_damage(struct fxd_display *d,const struct fxw_rect *rectangle)
{
 struct fxw_rect r;unsigned i;
 const struct fxw_rect screen={0,0,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT};
 if(!d || !rectangle || !intersect(rectangle,&screen,&r))return;
 if(d->cache_valid){struct fxw_rect hit;if(intersect(&r,&d->cache_client,&hit))d->cache_valid=0;}
 for(i=0;i<d->damage_count;++i){
  struct fxw_rect *old=d->damage+i;
  if(r.x>=old->x&&r.y>=old->y&&r.x+r.w<=old->x+old->w&&r.y+r.h<=old->y+old->h)return;
  if(old->x>=r.x&&old->y>=r.y&&old->x+old->w<=r.x+r.w&&old->y+old->h<=r.y+r.h){
   *old=r;return;
  }
 }
 if(d->damage_count==FXD_DAMAGE_LIMIT){d->damage[0]=screen;d->damage_count=1;return;}
 d->damage[d->damage_count++]=r;
}
/* A browser opening/closing changes its own surface, not the desktop palette. */
void fxd_browser_window(struct fxd_display *d,const struct fxw_manager *m,fx_handle h)
{
 fxw_handle order[FXW_MAX_WINDOWS];unsigned n;
 if(!d||!m||d->browser_terminal==h)return;
 n=fxw_order(m,order,FXW_MAX_WINDOWS);
 for(unsigned i=0;i<n;++i){
  const struct fxw_window *w=fxw_view(m,order[i]);
  if(w&&((h&&w->client==h)||(d->browser_terminal&&w->client==d->browser_terminal)))fxd_damage(d,&w->rect);
 }
 d->browser_terminal=h;d->cache_valid=0;
}
/* Subtract one opaque upper window. All inputs have bounded screen endpoints.
 * Pieces are disjoint; if fragmentation exceeds the cap, retain the original
 * damage instead of silently dropping any visible pixels. */
static int subtract_rect(struct fxw_rect source,struct fxw_rect cover,
    struct fxw_rect *out,unsigned *count)
{
 struct fxw_rect hit,pieces[4];unsigned n=0,i;
 if(!intersect(&source,&cover,&hit))pieces[n++]=source;
 else{
  if(source.y<hit.y)pieces[n++]=(struct fxw_rect){source.x,source.y,source.w,hit.y-source.y};
  if(hit.y+hit.h<source.y+source.h)pieces[n++]=(struct fxw_rect){source.x,hit.y+hit.h,source.w,source.y+source.h-hit.y-hit.h};
  if(source.x<hit.x)pieces[n++]=(struct fxw_rect){source.x,hit.y,hit.x-source.x,hit.h};
  if(hit.x+hit.w<source.x+source.w)pieces[n++]=(struct fxw_rect){hit.x+hit.w,hit.y,source.x+source.w-hit.x-hit.w,hit.h};
 }
 if(*count+n>FXD_DAMAGE_LIMIT)return 0;
 for(i=0;i<n;++i)out[(*count)++]=pieces[i];
 return 1;
}
void fxd_terminal_damage(struct fxd_display *d,const struct fxw_manager *m,fx_handle terminal,const struct fx_damage *td)
{
 fxw_handle order[FXW_MAX_WINDOWS];unsigned i,j,k,n;
 if(!d || !m || !td || !td->w || !td->h)return;
 n=fxw_order(m,order,FXW_MAX_WINDOWS);
 for(i=0;i<n;++i){
  const struct fxw_window *w=fxw_view(m,order[i]);struct fxl_parts p;struct fxw_rect r;
  struct fxw_rect visible[FXD_DAMAGE_LIMIT],next[FXD_DAMAGE_LIMIT];unsigned count=1;int overflow=0;
  if(!w || w->client!=terminal || !fxl_layout(w->rect,&p))continue;
  r=(struct fxw_rect){p.client.x+td->x*FXL_CELL_WIDTH,p.client.y+td->y*FXL_CELL_HEIGHT,
                     td->w*FXL_CELL_WIDTH,td->h*FXL_CELL_HEIGHT};
  if(!intersect(&r,&p.client,&r))continue;
  /* Defer large top-client updates until render has access to current cells. */
  if(i+1==n&&d->cache_valid&&d->cache_window==order[i]&&d->cache_terminal==terminal&&
     d->cache_focus==m->focus&&p.client.x==d->cache_client.x&&p.client.y==d->cache_client.y&&
     p.client.w==d->cache_client.w&&p.client.h==d->cache_client.h&&
     r.w==p.client.w&&r.h>=p.client.h/2){d->pending=1;d->pending_client=p.client;continue;}
  visible[0]=r;
  for(j=i+1;j<n&&count;++j){
   const struct fxw_window *upper=fxw_view(m,order[j]);unsigned next_count=0;
   if(!upper)continue;
   for(k=0;k<count;++k)if(!subtract_rect(visible[k],upper->rect,next,&next_count)){overflow=1;break;}
   if(overflow)break;
   count=next_count;for(k=0;k<count;++k)visible[k]=next[k];
  }
  if(overflow)fxd_damage(d,&r);
  else for(k=0;k<count;++k)fxd_damage(d,visible+k);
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
static void fill(struct fxd_display *d,const struct fxw_rect *clip,int x,int y,int w,int h,unsigned color)
{
 struct fxw_rect r;
 if(intersect(&(struct fxw_rect){x,y,w,h},clip,&r)){
  fxp_fill(r.x,r.y,r.w,r.h,color);++d->calls;
 }
}
static void glyph(struct fxd_display *d,const struct fxw_rect *clip,int x,int y,unsigned code,unsigned fg,unsigned bg,int wide)
{
 struct fxw_rect r;
 if(intersect(&(struct fxw_rect){x,y,wide?16:8,16},clip,&r)){
  fxp_glyph(x,y,(uint16_t)code,fg,bg,wide);++d->calls;
 }
}
static void text(struct fxd_display *d,const struct fxw_rect *clip,int x,int y,int width,const char *s,unsigned fg,unsigned bg)
{
 int used=0;
 if(!s)return;
 while(*s && used<width){
  unsigned c=(unsigned char)*s++,code=c;int wide=(c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);
  if(wide){if(!*s || used+2>width)break;code=(c<<8)|(unsigned char)*s++;}
  glyph(d,clip,x+used*8,y,code,fg,bg,wide);used+=wide?2:1;
 }
}
static void bevel(struct fxd_display *d,const struct fxw_rect *clip,const struct fxw_rect *r,unsigned face)
{
 fill(d,clip,r->x,r->y,r->w,r->h,face);
 fill(d,clip,r->x,r->y,r->w,2,15);fill(d,clip,r->x,r->y,2,r->h,15);
 fill(d,clip,r->x,r->y+r->h-2,r->w,2,5);fill(d,clip,r->x+r->w-2,r->y,2,r->h,5);
}
static void desktop(struct fxd_display *d,const struct fxw_rect *clip)
{
 struct fxw_rect icon=fxl_icon(),status=fxl_status();
 fill(d,clip,clip->x,clip->y,clip->w,clip->h,9);
 fill(d,clip,0,0,FXL_SCREEN_WIDTH,24,3);
 text(d,clip,12,4,62,"FX-WINDOW",15,3);
 /* Original geometric terminal icon: monitor, screen and stand. */
 bevel(d,clip,&(struct fxw_rect){icon.x+3,icon.y+3,42,32},12);
 fill(d,clip,icon.x+7,icon.y+7,34,23,0);
 fill(d,clip,icon.x+11,icon.y+12,2,2,10);
 fill(d,clip,icon.x+13,icon.y+14,2,2,10);
 fill(d,clip,icon.x+11,icon.y+16,2,2,10);
 fill(d,clip,icon.x+20,icon.y+19,10,2,10);
 fill(d,clip,icon.x+20,icon.y+35,8,6,12);
 fill(d,clip,icon.x+12,icon.y+41,24,3,15);
 text(d,clip,icon.x-8,icon.y+50,8,"Terminal",0,9);
 { struct fxw_rect folder=fxl_files_icon();
  fill(d,clip,folder.x+2,folder.y+12,44,28,15);
  fill(d,clip,folder.x+2,folder.y+6,20,6,15);
  fill(d,clip,folder.x+5,folder.y+16,38,2,0);
  text(d,clip,folder.x+4,folder.y+50,5,"Files",0,9);
 }
 fill(d,clip,status.x,status.y,status.w,status.h,12);
 fill(d,clip,status.x,status.y,status.w,1,15);
 text(d,clip,status.x,status.y+2,FXD_STATUS_CELLS,d->status,0,12);
}
static void button(struct fxd_display *d,const struct fxw_rect *clip,const struct fxw_rect *r,int close)
{
 int i;bevel(d,clip,r,12);
 if(close)for(i=4;i<12;++i){
  fill(d,clip,r->x+i,r->y+i,1,1,0);fill(d,clip,r->x+15-i,r->y+i,1,1,0);
 }else fill(d,clip,r->x+4,r->y+10,8,2,0);
}
static void browser_toolbar(struct fxd_display *d,const struct fxw_rect *clip,struct fxw_rect client)
{
 static const char *const labels[FXL_FILES_BUTTONS]={"Open","Up","A:","B:","Copy","Rename","Mkdir","Reload","^","v"};
 if(clip->y>=client.y+64||clip->y+clip->h<=client.y+18)return;
 for(unsigned i=0;i<FXL_FILES_BUTTONS;++i){
  struct fxw_rect r=fxl_files_button(client,i),hit;
  if(!intersect(&r,clip,&hit))continue;
  bevel(d,clip,&r,12);text(d,clip,r.x+4,r.y+(r.h==16?0:2),(r.w-8)/8,labels[i],0,12);
 }
}
static void paint_window(struct fxd_display *d,const struct fxw_rect *damage,const struct fxw_manager *m,const struct fx_system *s,fxw_handle handle,int client_only)
{
 const struct fxw_window *w=fxw_view(m,handle);const struct fx_terminal *t;
 struct fxl_parts p;struct fxw_rect clip,client_clip;
 const struct fxw_rect workspace={0,0,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT};
 int x,y,x0,x1,y0,y1,cols,rows;unsigned title_color;
 if(!w || !fxl_layout(w->rect,&p) || !intersect(&p.outer,damage,&clip) || !intersect(&clip,&workspace,&clip))return;
 fxp_clip(clip.x,clip.y,clip.w,clip.h);
 if(!client_only){
  bevel(d,&clip,&p.outer,12);
  title_color=m->focus==handle?3U:12U;
  fill(d,&clip,p.title.x,p.title.y,p.title.w,p.title.h,title_color);
  text(d,&clip,p.title.x+4,p.title.y+2,(p.minimize.x-p.title.x-8)/8,w->title,m->focus==handle?15U:0U,title_color);
  button(d,&clip,&p.minimize,0);button(d,&clip,&p.close,1);
 }
 unsigned base_bg=w->client==d->browser_terminal?15U:0U;
 fill(d,&clip,p.client.x,p.client.y,p.client.w,p.client.h,base_bg);
 t=fx_view(s,w->client);
 if(!t || !intersect(&p.client,&clip,&client_clip))return;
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
  /* Fill a colored run once, rather than rendering every padding space as
   * a separate 8x16 bitmap/fill (notably the selected Files row). */
  for(x=first;x<x1;){
   unsigned bg=t->cells[y*FX_MAX_COLS+x].color>>4;
   int end=x+1;
   while(end<x1&&(t->cells[y*FX_MAX_COLS+end].color>>4)==bg)++end;
   if(bg!=base_bg)fill(d,&client_clip,p.client.x+x*8,p.client.y+y*16,(end-x)*8,16,bg);
   x=end;
  }
  for(x=first;x<x1;++x){
   const struct fx_cell *c=&t->cells[y*FX_MAX_COLS+x];unsigned code=c->glyph?c->glyph:' ';
   int wide=c->wide==FX_WIDE_LEAD;
   if(c->wide==FX_WIDE_TAIL)continue;
   if(wide && (x+1>=cols || c[1].wide!=FX_WIDE_TAIL || c[1].glyph!=c->glyph)){wide=0;code='?';}
   /* The clipped client background was already cleared above. Most shell
    * cells are blank: do not clear their sixteen scanlines a second time. */
   if(!wide&&code==' ')continue;
   if(!wide&&code<128&&x+1<x1&&!c[1].wide&&c[1].glyph>32&&c[1].glyph<128&&c[1].color==c->color){
    fxp_glyph_pair(p.client.x+x*8,p.client.y+y*16,code,c[1].glyph,c->color&15U,c->color>>4);
    ++d->calls;++x;continue;
   }
   glyph(d,&client_clip,p.client.x+x*8,p.client.y+y*16,code,c->color&15U,(c->color>>4)&15U,wide);
  }
 }
 if(m->focus==handle && t->cursor && t->x<cols && t->y<rows){
  const struct fx_cell *c=&t->cells[t->y*FX_MAX_COLS+t->x];
  fill(d,&client_clip,p.client.x+t->x*8,p.client.y+t->y*16+14,c->wide==FX_WIDE_LEAD?16:8,2,15);
 }
 if(w->client==d->browser_terminal)browser_toolbar(d,&client_clip,p.client);
}
static int same_rect(const struct fxw_rect *a,const struct fxw_rect *b)
{return a->x==b->x&&a->y==b->y&&a->w==b->w&&a->h==b->h;}
static const struct fx_terminal *cache_top(const struct fxw_manager *m,const struct fx_system *s,
    fxw_handle *handle,struct fxw_rect *client)
{
 fxw_handle order[FXW_MAX_WINDOWS];unsigned n=fxw_order(m,order,FXW_MAX_WINDOWS);
 const struct fxw_window *w;const struct fx_terminal *t;struct fxl_parts p;
 if(!n)return 0;
 *handle=order[n-1];w=fxw_view(m,*handle);
 if(!w||!fxl_layout(w->rect,&p)||!(t=fx_view(s,w->client)))return 0;
 if(p.client.x<0||p.client.y<0||p.client.x+p.client.w>FXL_SCREEN_WIDTH||
    p.client.y+p.client.h>FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT||
    p.client.w!=t->cols*8||p.client.h!=t->rows*16)return 0;
 *client=p.client;return t;
}
static void cursor_damage(struct fxd_display *d,const struct fxw_rect *client,unsigned x,unsigned y,unsigned cols,unsigned rows)
{
 struct fxw_rect r;
 if(x>=cols||y>=rows)return;
 /* Include both halves if the cursor is on either half of a wide glyph. */
 r=(struct fxw_rect){client->x+(int)(x?x-1:0)*8,client->y+(int)y*16,x?24:16,16};
 if(intersect(&r,client,&r))fxd_damage(d,&r);
}
static void prepare_cached_update(struct fxd_display *d,const struct fxw_manager *m,const struct fx_system *s)
{
 struct fxw_rect client;fxw_handle handle;const struct fx_terminal *t;
 unsigned y,score,best=0;int shift=0,candidate,rows,distance,direction;
 if(!d->pending)return;
 d->pending=0;t=cache_top(m,s,&handle,&client);
 if(!d->valid||!d->cache_valid||!t||handle!=d->cache_window||m->focus!=d->cache_focus||
    !same_rect(&client,&d->cache_client)||t->cols!=d->cache_cols||t->rows!=d->cache_rows){fxd_damage(d,&d->pending_client);return;}
 rows=(int)t->rows;
 for(y=0;y<t->rows;++y)if(!memcmp(t->cells+y*FX_MAX_COLS,d->cache+y*FX_MAX_COLS,t->cols*sizeof(struct fx_cell)))++best;
 /* Browser toolbar pixels are not terminal cells and must never scroll.
  * Prefer zero, then smaller shifts. A distance n can match at most
  * rows-n rows; stop once no remaining candidate can beat the best. */
 for(distance=1;t!=fx_view(s,d->browser_terminal)&&distance<rows&&best<(unsigned)(rows-distance);++distance){
  for(direction=-1;direction<=1;direction+=2){
   candidate=direction<0?-distance:distance;score=0;
   for(y=(unsigned)(candidate>0?candidate:0);y<t->rows&&((int)y-candidate)<rows;++y){
    int old=(int)y-candidate;
    if(!memcmp(t->cells+y*FX_MAX_COLS,d->cache+old*FX_MAX_COLS,t->cols*sizeof(struct fx_cell)))++score;
   }
   if(score>best&&score*2>=t->rows){best=score;shift=candidate;}
   if(best>=(unsigned)(rows-distance))break;
  }
 }
 /* The retained pixels outside the old ink band are all black. Preserve
  * them in place instead of copying a mostly empty terminal's full width.
  * Colored spaces and both SJIS halves conservatively count as ink. */
 if(shift){
  unsigned x,left=t->cols,right=0;
  for(y=0;y<t->rows;++y)for(x=0;x<t->cols;++x){
   const struct fx_cell *cell=d->cache+y*FX_MAX_COLS+x;
   if((cell->glyph&&cell->glyph!=' ')||(cell->color>>4)||cell->wide){
    if(x<left)left=x;
    if(x+1>right)right=x+1;
   }
  }
  if(right>left)d->scroll_rect=(struct fxw_rect){client.x+(int)left*8,client.y,(int)(right-left)*8,client.h};
  else shift=0;
 }
 for(y=0;y<t->rows;++y){
  int old=(int)y-shift;unsigned first=0,last=t->cols;const struct fx_cell *current,*base;
  /* Scroll leaves exposed pixels untouched. Their comparison base is the
   * old destination row, whereas retained pixels came from the shifted row. */
  if(old<0||old>=rows)old=(int)y;
  current=t->cells+y*FX_MAX_COLS;base=d->cache+old*FX_MAX_COLS;
  while(first<last&&!memcmp(current+first,base+first,sizeof(struct fx_cell)))++first;
  while(last>first&&!memcmp(current+last-1,base+last-1,sizeof(struct fx_cell)))--last;
  if(first<last){
   struct fxw_rect row;
   if(first)--first;
   if(last<t->cols)++last; /* Conservative SJIS lead/trailing-cell repair. */
   row=(struct fxw_rect){client.x+(int)first*8,client.y+(int)y*16,(int)(last-first)*8,16};fxd_damage(d,&row);
  }
 }
 if(d->cache_cursor&&m->focus==handle){
  if(!shift)cursor_damage(d,&client,d->cache_x,d->cache_y,t->cols,t->rows);
 }
 if(t->cursor&&m->focus==handle)cursor_damage(d,&client,t->x,t->y,t->cols,t->rows);
 d->scroll_dy=shift*16;
 /* No pixels changed: retain the rendered cell cache and update only cursor
  * metadata (e.g. an invisible cursor moved). No idle-loop cell copying. */
 if(!d->damage_count&&!d->scroll_dy){d->cache_x=t->x;d->cache_y=t->y;d->cache_cursor=t->cursor;}
}
static void erase_cached_cursor(struct fxd_display *d)
{
 unsigned x=d->cache_x,y=d->cache_y;const struct fx_cell *c;unsigned code;int wide;
 if(!d->cache_cursor||d->cache_focus!=d->cache_window||x>=d->cache_cols||y>=d->cache_rows)return;
 c=d->cache+y*FX_MAX_COLS+x;
 if(c->wide==FX_WIDE_TAIL&&x){--x;--c;}
 wide=c->wide==FX_WIDE_LEAD;code=c->glyph?c->glyph:' ';
 fxp_clip(d->cache_client.x,d->cache_client.y,d->cache_client.w,d->cache_client.h);
 glyph(d,&d->cache_client,d->cache_client.x+(int)x*8,d->cache_client.y+(int)y*16,code,c->color&15U,c->color>>4,wide);
}
static void snapshot_cache(struct fxd_display *d,const struct fxw_manager *m,const struct fx_system *s)
{
 struct fxw_rect client;fxw_handle handle;const struct fx_terminal *t=cache_top(m,s,&handle,&client);unsigned y;
 d->cache_valid=0;if(!t)return;
 d->cache_window=handle;d->cache_focus=m->focus;d->cache_terminal=fxw_view(m,handle)->client;
 d->cache_client=client;d->cache_cols=t->cols;d->cache_rows=t->rows;
 d->cache_x=t->x;d->cache_y=t->y;d->cache_cursor=t->cursor;
 for(y=0;y<t->rows;++y)memcpy(d->cache+y*FX_MAX_COLS,t->cells+y*FX_MAX_COLS,t->cols*sizeof(struct fx_cell));
 d->cache_valid=1;
}
static int in_workspace(const struct fxw_rect *r)
{
 return r->x>=0&&r->y>=0&&r->w>0&&r->h>0&&r->w<=FXL_SCREEN_WIDTH-r->x&&
        r->h<=FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT-r->y;
}
int fxd_move_window(struct fxd_display *d,struct fxw_manager *m,const struct fx_system *s,
    fxw_handle window,int32_t x,int32_t y)
{
 const struct fxw_window *w;const struct fx_terminal *t;fxw_handle top=0;
 struct fxw_rect old={0,0,0,0},client,next,exposed[FXD_DAMAGE_LIMIT],ignored;
 unsigned row,count=0;int reusable=0,result,copied;
 if(!d||!m||!s)return FXW_INVALID;
 w=fxw_view(m,window);if(w)old=w->rect;
 if(w&&d->valid&&d->cache_valid&&!d->pending&&!d->damage_count&&!m->damage.w&&
    d->cache_window==window&&d->cache_focus==window&&m->focus==window&&in_workspace(&old)){
  t=cache_top(m,s,&top,&client);
  if(t&&top==window&&d->cache_terminal==w->client&&same_rect(&client,&d->cache_client)&&
     t->cols==d->cache_cols&&t->rows==d->cache_rows&&t->x==d->cache_x&&t->y==d->cache_y&&
     t->cursor==d->cache_cursor){
   reusable=1;
   for(row=0;row<t->rows;++row)
    if(memcmp(t->cells+row*FX_MAX_COLS,d->cache+row*FX_MAX_COLS,t->cols*sizeof(struct fx_cell))){reusable=0;break;}
  }
 }
 /* Preserve the ordinary move contract, including stale handles and clamping.
  * This is the sole model move. Fallback retains its normal model damage. */
 result=fxw_move(m,window,x,y);if(result!=FXW_OK)return result;
 w=fxw_view(m,window);next=w->rect;
 if(!reusable||!in_workspace(&next)||same_rect(&old,&next))return FXW_OK;
 fxp_begin_draw();fxp_clip(0,0,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT);
 copied=fxp_copy(old.x,old.y,old.w,old.h,next.x,next.y);
 fxp_end_draw();
 if(copied<=0)return FXW_OK;
 /* The whole opaque window, including title and cursor, is now at its new
  * position. Repair only pixels exposed at the old position. There was no
  * prior model damage, so acknowledging this move cannot lose another update. */
 if(!subtract_rect(old,next,exposed,&count))return FXW_OK;
 (void)fxw_take_damage(m,&ignored);
 for(row=0;row<count;++row)fxd_damage(d,exposed+row);
 snapshot_cache(d,m,s);return FXW_OK;
}
#if !defined(__m68k__)
/* Host pixel tests compare visibility culling with the original painter. */
static int cull_hidden=1;
void fxd_test_cull_hidden(int enabled){cull_hidden=enabled;}
#else
#define cull_hidden 1
#endif
static void paint_visible(struct fxd_display *d,struct fxw_rect clip,
    const struct fxw_manager *m,const struct fx_system *s,const fxw_handle *order,unsigned n,unsigned layer)
{
 struct fxw_rect visible[FXD_DAMAGE_LIMIT],next[FXD_DAMAGE_LIMIT];unsigned count=1;
 const struct fxw_rect workspace={0,0,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT};
 visible[0]=clip;
 for(unsigned i=layer;i<n&&count;++i){
  const struct fxw_window *upper=fxw_view(m,order[i]);struct fxw_rect cover;struct fxl_parts parts;unsigned next_count=0;
  if(!upper||!fxl_layout(upper->rect,&parts)||!intersect(&parts.outer,&workspace,&cover))continue;
  for(unsigned j=0;j<count;++j)if(!subtract_rect(visible[j],cover,next,&next_count)){
   /* Bound fragmentation without dropping any pixels. The old painter is
    * always a correct fallback, including partially covered frames. */
   count=1;visible[0]=clip;goto paint;
  }
  count=next_count;for(unsigned j=0;j<count;++j)visible[j]=next[j];
 }
paint:
 for(unsigned i=0;i<count;++i){
  struct fxw_rect *r=visible+i;fxp_clip(r->x,r->y,r->w,r->h);
  if(layer)paint_window(d,r,m,s,order[layer-1],0);else desktop(d,r);
 }
}
unsigned fxd_render(struct fxd_display *d,const struct fxw_manager *m,const struct fx_system *s)
{
 struct fxw_rect clip;fxw_handle order[FXW_MAX_WINDOWS];unsigned i,j,n;
 struct fxl_parts top_parts;const struct fxw_window *top=0;int top_client=0;
 if(!d || !m || !s)return 0;
 if(!d->valid){const struct fxw_rect all={0,0,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT};fxd_damage(d,&all);}
 d->scroll_dy=0;prepare_cached_update(d,m,s);
 if(!d->damage_count&&!d->scroll_dy)return 0;
 d->calls=0;fxp_begin_draw();n=fxw_order(m,order,FXW_MAX_WINDOWS);
 if(n){
  top=fxw_view(m,order[n-1]);
  top_client=top&&fx_view(s,top->client)&&fxl_layout(top->rect,&top_parts);
 }
 if(d->scroll_dy){
  erase_cached_cursor(d);
  fxp_clip(d->cache_client.x,d->cache_client.y,d->cache_client.w,d->cache_client.h);
  if(fxp_scroll(d->scroll_rect.x,d->scroll_rect.y,d->scroll_rect.w,d->scroll_rect.h,d->scroll_dy)<=0)
   fxd_damage(d,&d->cache_client);
 }
 for(j=0;j<d->damage_count;++j){
  clip=d->damage[j];fxp_clip(clip.x,clip.y,clip.w,clip.h);
  /* A topmost opaque client completely replaces everything beneath it.
   * Avoid painting desktop, lower windows and the frame's grey face only to
   * immediately overwrite them with the terminal's black background. */
  if(top_client&&clip.x>=top_parts.client.x&&clip.y>=top_parts.client.y&&
     clip.x+clip.w<=top_parts.client.x+top_parts.client.w&&
     clip.y+clip.h<=top_parts.client.y+top_parts.client.h&&
     clip.y+clip.h<=FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT)
   paint_window(d,&clip,m,s,order[n-1],1);
  else if(cull_hidden){
   for(i=0;i<=n;++i)paint_visible(d,clip,m,s,order,n,i);
  }else{
   desktop(d,&clip);
   for(i=0;i<n;++i)paint_window(d,&clip,m,s,order[i],0);
  }
 }
 fxp_end_draw();d->valid=1;d->damage_count=0;snapshot_cache(d,m,s);return d->calls;
}
