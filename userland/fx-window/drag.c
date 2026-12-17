/* SPDX-License-Identifier: MIT */
#include "drag.h"
#include "layout.h"
static const struct fxw_window *visible(const struct fxw_manager *m,fxw_handle handle)
{
 const struct fxw_window *w;
 if(!m||m->width<1||m->height<1||m->width>FXW_MAX_EXTENT||m->height>FXW_MAX_EXTENT||
    m->focus!=handle)return 0;
 w=fxw_view(m,handle);
 if(!w||w->minimized||w->rect.w<1||w->rect.h<1||w->rect.w>m->width||w->rect.h>m->height||
    w->rect.x<0||w->rect.y<0||w->rect.x>m->width-w->rect.w||w->rect.y>m->height-w->rect.h)return 0;
 return w;
}
/* offset and limit are bounded by FXW_MAX_EXTENT. Their sum is representable;
 * subtract mouse-offset only after proving the result is in [0,limit]. */
static int32_t position(int32_t mouse,int32_t offset,int32_t limit)
{
 if(mouse<=offset)return 0;
 if(mouse>=limit+offset)return limit;
 return mouse-offset;
}
int fxdrag_begin(struct fxdrag_state *d,const struct fxw_manager *m,fxw_handle handle,int32_t x,int32_t y)
{
 const struct fxw_window *w;
 if(!d)return 0;
 d->active=0;
 w=visible(m,handle);
 if(!w||fxl_hit(w->rect,x,y)!=FXL_TITLE)return 0;
 d->window=handle;d->preview=w->rect;
 d->offset_x=x-w->rect.x;d->offset_y=y-w->rect.y;d->active=1;return 1;
}
int fxdrag_motion(struct fxdrag_state *d,const struct fxw_manager *m,int32_t x,int32_t y)
{
 const struct fxw_window *w;
 if(!d||!d->active)return 0;
 w=visible(m,d->window);
 if(!w||d->offset_x<0||d->offset_y<0||d->offset_x>FXW_MAX_EXTENT||d->offset_y>FXW_MAX_EXTENT){d->active=0;return 0;}
 d->preview=(struct fxw_rect){position(x,d->offset_x,m->width-w->rect.w),
                            position(y,d->offset_y,m->height-w->rect.h),w->rect.w,w->rect.h};
 return 1;
}
int fxdrag_finish(struct fxdrag_state *d,struct fxw_manager *m,int commit)
{
 if(!d||!d->active)return 0;
 d->active=0;
 if(!commit||!visible(m,d->window))return 0;
 return fxw_move(m,d->window,d->preview.x,d->preview.y)==FXW_OK;
}
