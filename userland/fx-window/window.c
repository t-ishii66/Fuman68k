/* SPDX-License-Identifier: MIT */
#include "window.h"
#include <string.h>
static fxw_handle handle(const struct fxw_manager *m,unsigned slot)
{return ((fxw_handle)m->windows[slot].generation<<16)|(slot+1U);}
static struct fxw_window *lookup(struct fxw_manager *m,fxw_handle h)
{
 unsigned n=h&65535U;
 if(!n||n>FXW_MAX_WINDOWS||!m->windows[n-1U].active||m->windows[n-1U].generation!=(h>>16))return 0;
 return &m->windows[n-1U];
}
const struct fxw_window *fxw_view(const struct fxw_manager *m,fxw_handle h)
{
 unsigned n=h&65535U;
 if(!n||n>FXW_MAX_WINDOWS||!m->windows[n-1U].active||m->windows[n-1U].generation!=(h>>16))return 0;
 return &m->windows[n-1U];
}
int fxw_initialize(struct fxw_manager *m,int32_t width,int32_t height)
{
 unsigned i;memset(m,0,sizeof *m);
 if(width<1||height<1||width>FXW_MAX_EXTENT||height>FXW_MAX_EXTENT)return FXW_INVALID;
 m->width=width;m->height=height;
 for(i=0;i<FXW_MAX_WINDOWS;++i)m->windows[i].generation=1;
 m->damage.w=width;m->damage.h=height;return FXW_OK;
}
int fxw_clip(const struct fxw_manager *m,struct fxw_rect *r)
{
 if(m->width<1||m->height<1||r->w<1||r->h<1)goto empty;
 /* Compare before addition: even INT32_MIN coordinates and INT32_MAX extents
  * do not overflow. A surviving negative-coordinate sum is strictly positive. */
 if(r->x<0){if(r->x<=-r->w)goto empty;r->w+=r->x;r->x=0;}
 if(r->y<0){if(r->y<=-r->h)goto empty;r->h+=r->y;r->y=0;}
 if(r->x>=m->width||r->y>=m->height)goto empty;
 if(r->w>m->width-r->x)r->w=m->width-r->x;
 if(r->h>m->height-r->y)r->h=m->height-r->y;
 return 1;
empty:
 memset(r,0,sizeof *r);return 0;
}
static void damage(struct fxw_manager *m,struct fxw_rect r)
{
 struct fxw_rect *d=&m->damage;int32_t right,bottom;
 if(!fxw_clip(m,&r))return;
 if(!d->w){*d=r;return;}
 right=d->x+d->w;bottom=d->y+d->h;
 if(right<r.x+r.w)right=r.x+r.w;
 if(bottom<r.y+r.h)bottom=r.y+r.h;
 if(d->x>r.x)d->x=r.x;
 if(d->y>r.y)d->y=r.y;
 d->w=right-d->x;d->h=bottom-d->y;
}
static int title_valid(const char *p)
{
 unsigned i;if(!p)return 0;
 for(i=0;i<FXW_TITLE_BYTES;++i)if(!p[i])return 1;
 return 0;
}
static void geometry(const struct fxw_manager *m,struct fxw_rect *r)
{
 if(r->w>m->width)r->w=m->width;
 if(r->h>m->height)r->h=m->height;
 if(r->x<0)r->x=0;
 if(r->y<0)r->y=0;
 if(r->x>m->width-r->w)r->x=m->width-r->w;
 if(r->y>m->height-r->h)r->y=m->height-r->h;
}
static void remove_z(struct fxw_manager *m,unsigned slot)
{
 unsigned i,j;
 for(i=0;i<m->count;++i)if(m->z[i]==slot){
  for(j=i+1U;j<m->count;++j)m->z[j-1U]=m->z[j];
  --m->count;return;
 }
}
static void set_focus(struct fxw_manager *m,fxw_handle next)
{
 struct fxw_window *p=lookup(m,m->focus);
 if(m->focus==next)return;
 if(p&&!p->minimized)damage(m,p->rect);
 m->focus=next;p=lookup(m,next);if(p&&!p->minimized)damage(m,p->rect);
}
static void top_focus(struct fxw_manager *m)
{set_focus(m,m->count?handle(m,m->z[m->count-1U]):0);}
fxw_handle fxw_open(struct fxw_manager *m,struct fxw_rect r,const char *title,uint32_t client)
{
 unsigned i;struct fxw_window *p;char title_copy[FXW_TITLE_BYTES];
 if(m->width<1||m->height<1||r.w<1||r.h<1||r.w>FXW_MAX_EXTENT||r.h>FXW_MAX_EXTENT||!title_valid(title))return 0;
 strcpy(title_copy,title);
 for(i=0;i<FXW_MAX_WINDOWS;++i)if(!m->windows[i].active&&!m->windows[i].retired){
  p=&m->windows[i];geometry(m,&r);p->rect=r;p->client=client;
  memset(p->title,0,sizeof p->title);strcpy(p->title,title_copy);p->active=1;p->minimized=0;
  m->z[m->count++]=(uint8_t)i;damage(m,r);set_focus(m,handle(m,i));return handle(m,i);
 }
 return 0;
}
int fxw_focus(struct fxw_manager *m,fxw_handle h)
{
 struct fxw_window *p=lookup(m,h);unsigned i=h&65535U;
 if(!p||p->minimized)return FXW_INVALID;
 /* Clicking an already focused top window does not expose any pixels.
  * Avoid a full repaint before the first drag motion can be consumed. */
 if(m->focus==h&&m->count&&m->z[m->count-1U]==i-1U)return FXW_OK;
 remove_z(m,i-1U);m->z[m->count++]=(uint8_t)(i-1U);damage(m,p->rect);set_focus(m,h);return FXW_OK;
}
int fxw_close(struct fxw_manager *m,fxw_handle h)
{
 struct fxw_window *p=lookup(m,h);unsigned i=h&65535U;int focused=m->focus==h;
 if(!p)return FXW_INVALID;
 if(!p->minimized){damage(m,p->rect);remove_z(m,i-1U);}
 p->active=0;p->minimized=0;p->client=0;memset(p->title,0,sizeof p->title);
 if(p->generation==65535U)p->retired=1;else ++p->generation;
 if(focused)top_focus(m);
 return FXW_OK;
}
int fxw_move(struct fxw_manager *m,fxw_handle h,int32_t x,int32_t y)
{
 struct fxw_window *p=lookup(m,h);struct fxw_rect next;
 if(!p)return FXW_INVALID;
 next=p->rect;next.x=x;next.y=y;geometry(m,&next);
 if(next.x==p->rect.x&&next.y==p->rect.y)return FXW_OK;
 if(!p->minimized){damage(m,p->rect);damage(m,next);}
 p->rect=next;return FXW_OK;
}
int fxw_minimize(struct fxw_manager *m,fxw_handle h)
{
 struct fxw_window *p=lookup(m,h);
 if(!p)return FXW_INVALID;
 if(p->minimized)return FXW_OK;
 damage(m,p->rect);remove_z(m,(h&65535U)-1U);p->minimized=1;
 if(m->focus==h)top_focus(m);
 return FXW_OK;
}
int fxw_restore(struct fxw_manager *m,fxw_handle h)
{
 struct fxw_window *p=lookup(m,h);
 if(!p)return FXW_INVALID;
 if(p->minimized){p->minimized=0;m->z[m->count++]=(uint8_t)((h&65535U)-1U);damage(m,p->rect);set_focus(m,h);return FXW_OK;}
 return fxw_focus(m,h);
}
int fxw_title(struct fxw_manager *m,fxw_handle h,const char *title)
{
 struct fxw_window *p=lookup(m,h);char title_copy[FXW_TITLE_BYTES];
 if(!p||!title_valid(title))return FXW_INVALID;
 strcpy(title_copy,title);memset(p->title,0,sizeof p->title);strcpy(p->title,title_copy);
 if(!p->minimized)damage(m,p->rect);
 return FXW_OK;
}
fxw_handle fxw_hit(const struct fxw_manager *m,int32_t x,int32_t y)
{
 unsigned n=m->count;
 if(x<0||y<0||x>=m->width||y>=m->height)return 0;
 while(n){unsigned i=m->z[--n];const struct fxw_rect *r=&m->windows[i].rect;
  if(x>=r->x&&y>=r->y&&x-r->x<r->w&&y-r->y<r->h)return handle(m,i);
 }
 return 0;
}
int fxw_take_damage(struct fxw_manager *m,struct fxw_rect *out)
{
 if(!out)return FXW_INVALID;
 *out=m->damage;memset(&m->damage,0,sizeof m->damage);return out->w?1:0;
}
unsigned fxw_order(const struct fxw_manager *m,fxw_handle *out,unsigned capacity)
{
 unsigned i,n=m->count;if(!out)return 0;if(n>capacity)n=capacity;
 for(i=0;i<n;++i)out[i]=handle(m,m->z[i]);
 return n;
}
