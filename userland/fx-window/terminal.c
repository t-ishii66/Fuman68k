/* SPDX-License-Identifier: MIT */
#include "terminal.h"
#include <string.h>
static struct fx_slot *lookup(struct fx_system *s,fx_handle h)
{
 unsigned n=h&65535U;
 if(!n||n>FX_MAX_TERMINALS)return 0;
 if(!s->slot[n-1].active||s->slot[n-1].generation!=(h>>16))return 0;
 return &s->slot[n-1];
}
const struct fx_terminal *fx_view(const struct fx_system *s,fx_handle h)
{
 unsigned n=h&65535U;
 if(!n||n>FX_MAX_TERMINALS||!s->slot[n-1].active||s->slot[n-1].generation!=(h>>16))return 0;
 return &s->slot[n-1].terminal;
}
static void damage(struct fx_terminal *t,unsigned x,unsigned y,unsigned w,unsigned h)
{
 struct fx_damage *d=&t->damage;unsigned right,bottom;
 if(!w||!h||x>=t->cols||y>=t->rows)return;
 if(w>t->cols-x)w=t->cols-x;
 if(h>t->rows-y)h=t->rows-y;
 if(!d->w){d->x=x;d->y=y;d->w=w;d->h=h;return;}
 right=d->x+d->w;bottom=d->y+d->h;
 if(right<x+w)right=x+w;
 if(bottom<y+h)bottom=y+h;
 if(d->x>x)d->x=x;
 if(d->y>y)d->y=y;
 d->w=right-d->x;d->h=bottom-d->y;
}
static void blank(struct fx_terminal *t,unsigned x,unsigned y)
{
 struct fx_cell *c=&t->cells[y*FX_MAX_COLS+x];
 c->glyph=' ';c->color=t->color;c->wide=0;damage(t,x,y,1,1);
}
static void erase_cell(struct fx_terminal *t,unsigned x,unsigned y)
{
 unsigned wide=t->cells[y*FX_MAX_COLS+x].wide;
 if(wide==FX_WIDE_LEAD&&x+1<t->cols)blank(t,x+1,y);
 if(wide==FX_WIDE_TAIL&&x)blank(t,x-1,y);
 blank(t,x,y);
}
static void clear(struct fx_terminal *t)
{
 unsigned x,y;struct fx_cell empty={' ',t->color,0};
 for(y=0;y<t->rows;++y)for(x=0;x<t->cols;++x)t->cells[y*FX_MAX_COLS+x]=empty;
 damage(t,0,0,t->cols,t->rows);
}
static void reset_display(struct fx_terminal *t)
{
 t->color=7;t->cursor=1;t->x=t->y=t->wrap=t->pending=t->escape=0;
 t->param_count=t->private_mode=t->bad=0;clear(t);
}
void fx_initialize(struct fx_system *s)
{
 unsigned i;memset(s,0,sizeof *s);
 for(i=0;i<FX_MAX_TERMINALS;++i)s->slot[i].generation=1;
}
fx_handle fx_open(struct fx_system *s,unsigned cols,unsigned rows)
{
 unsigned i;
 if(cols<2||cols>FX_MAX_COLS||!rows||rows>FX_MAX_ROWS)return 0;
 for(i=0;i<FX_MAX_TERMINALS;++i)if(!s->slot[i].active&&!s->slot[i].retired){
  struct fx_slot *p=&s->slot[i];fx_handle h=((fx_handle)p->generation<<16)|(i+1);
  memset(&p->terminal,0,sizeof p->terminal);p->terminal.cols=cols;p->terminal.rows=rows;
  reset_display(&p->terminal);p->active=1;if(!s->focus)s->focus=h;return h;
 }
 return 0;
}
int fx_close(struct fx_system *s,fx_handle h)
{
 struct fx_slot *p=lookup(s,h);unsigned i;
 if(!p)return FX_INVALID;
 p->active=0;memset(&p->terminal,0,sizeof p->terminal);
 if(p->generation==65535U)p->retired=1;else ++p->generation;
 if(s->focus==h){
  s->focus=0;
  for(i=0;i<FX_MAX_TERMINALS;++i)if(s->slot[i].active){
   s->focus=((fx_handle)s->slot[i].generation<<16)|(i+1);break;
  }
 }
 return FX_OK;
}
int fx_focus(struct fx_system *s,fx_handle h)
{
 if(!lookup(s,h))return FX_INVALID;
 s->focus=h;return FX_OK;
}
static void newline(struct fx_terminal *t)
{
 unsigned x;
 t->wrap=0;
 if(t->y+1<t->rows){++t->y;return;}
 memmove(t->cells,t->cells+FX_MAX_COLS,(t->rows-1U)*FX_MAX_COLS*sizeof *t->cells);
 for(x=0;x<t->cols;++x)blank(t,x,t->rows-1U);
 damage(t,0,0,t->cols,t->rows);
}
/* Whole-line operations preserve both cells of a Shift-JIS glyph. */
static void lines(struct fx_terminal *t,unsigned n,int insert)
{
 unsigned y,x,remaining=t->rows-t->y;
 if(n>remaining)n=remaining;
 if(insert){
  memmove(t->cells+(t->y+n)*FX_MAX_COLS,t->cells+t->y*FX_MAX_COLS,
          (remaining-n)*FX_MAX_COLS*sizeof *t->cells);
  for(y=t->y;y<t->y+n;++y)for(x=0;x<t->cols;++x)blank(t,x,y);
 }else{
  memmove(t->cells+t->y*FX_MAX_COLS,t->cells+(t->y+n)*FX_MAX_COLS,
          (remaining-n)*FX_MAX_COLS*sizeof *t->cells);
  for(y=t->rows-n;y<t->rows;++y)for(x=0;x<t->cols;++x)blank(t,x,y);
 }
 damage(t,0,t->y,t->cols,remaining);t->wrap=0;
}
static void glyph(struct fx_terminal *t,unsigned code,unsigned width)
{
 unsigned i;
 if(t->wrap||t->x+width>t->cols){t->x=0;newline(t);}
 for(i=0;i<width;++i)erase_cell(t,t->x+i,t->y);
 for(i=0;i<width;++i){
  struct fx_cell *c=&t->cells[t->y*FX_MAX_COLS+t->x+i];
  c->glyph=code;c->color=t->color;c->wide=width==1?0:i?FX_WIDE_TAIL:FX_WIDE_LEAD;
 }
 damage(t,t->x,t->y,width,1);
 if(t->x+width==t->cols){t->x=t->cols-1U;t->wrap=1;}else t->x+=width;
}
static unsigned param(struct fx_terminal *t,unsigned n,unsigned fallback)
{return n<t->param_count&&t->params[n]?t->params[n]:fallback;}
static void csi(struct fx_terminal *t,unsigned final)
{
 unsigned n=param(t,0,1),x,y,i,mode=t->params[0];
 if(t->bad)return;
 if(t->private_mode){if(mode==25&&(final=='h'||final=='l'))t->cursor=final=='h';return;}
 switch(final){
 case 'A':t->y=n>t->y?0:t->y-n;break;
 case 'B':t->y=n>=(unsigned)(t->rows-t->y)?t->rows-1U:t->y+n;break;
 case 'C':t->x=n>=(unsigned)(t->cols-t->x)?t->cols-1U:t->x+n;break;
 case 'D':t->x=n>t->x?0:t->x-n;break;
 case 'L':lines(t,n,1);break;
 case 'M':lines(t,n,0);break;
 case 'H':case 'f':
  y=param(t,0,1)-1;x=param(t,1,1)-1;
  t->x=x<t->cols?x:t->cols-1U;t->y=y<t->rows?y:t->rows-1U;break;
 case 'J':
  if(mode>2)break;
  for(y=0;y<t->rows;++y)for(x=0;x<t->cols;++x)
   if(mode==2||(mode==0&&(y>t->y||(y==t->y&&x>=t->x)))||
      (mode==1&&(y<t->y||(y==t->y&&x<=t->x))))erase_cell(t,x,y);
  break;
 case 'K':
  if(mode>2)break;
  for(x=0;x<t->cols;++x)if(mode==2||(mode==0&&x>=t->x)||(mode==1&&x<=t->x))erase_cell(t,x,t->y);
  break;
 case 'm':
  for(i=0;i<t->param_count;++i){unsigned v=t->params[i];
   if(!v)t->color=7;
   else if(v==1)t->color|=8;
   else if(v==22)t->color&=247;
   else if(v>=30&&v<=37)t->color=(t->color&240)|(v-30);
   else if(v>=40&&v<=47)t->color=(t->color&15)|((v-40)<<4);
   else if(v==39)t->color=(t->color&240)|7;
   else if(v==49)t->color&=15;
   else if(v==7)t->color=(t->color>>4)|(t->color<<4);
  }
  break;
 default:break;
 }
 t->wrap=0;
}
static void feed(struct fx_terminal *t,unsigned b)
{
 if(t->pending){
  unsigned lead=t->pending;t->pending=0;
  if((b>=0x40&&b<=0x7e)||(b>=0x80&&b<=0xfc)){glyph(t,(lead<<8)|b,2);return;}
  glyph(t,'?',1); /* Invalid trail is processed again, preserving control bytes. */
 }
 /* Human68k's ESC '=' addressing transmits row, then column, plus 32.
  * Keep the two-byte command intact across separate WRITE calls. */
 if(t->escape==3||t->escape==4){
  if(b>=32&&b!=127){
   if(t->escape==3){t->params[0]=(uint16_t)(b-32);t->escape=4;}
   else{t->y=t->params[0]<t->rows?t->params[0]:t->rows-1U;
    t->x=b-32<t->cols?b-32:t->cols-1U;t->wrap=t->escape=0;}
   return;
  }
  t->escape=0; /* Invalid position byte is processed as a control. */
 }
 if(b==27){t->escape=1;return;}
 if(b<32||b==127){
  switch(b){
  case '\r':t->x=t->wrap=0;break;
  case '\n':newline(t);break;
  case '\b':t->wrap=0;if(t->x)--t->x;break;
  case '\t':{unsigned n=8-(t->x%8);while(n--)glyph(t,' ',1);break;}
  case '\f':case 26:clear(t);t->x=t->y=t->wrap=t->escape=0;break;
  default:break;
  }
  return;
 }
 if(t->escape==1){
  t->escape=0;
  if(b=='['){memset(t->params,0,sizeof t->params);t->param_count=1;t->private_mode=t->bad=0;t->escape=2;}
  else if(b=='=')t->escape=3;
  else if(b=='M'){if(t->y)--t->y;else lines(t,1,1);t->wrap=0;}
  else if(b=='D')newline(t);
  else if(b=='E'){t->x=0;newline(t);}
  else if(b=='c')reset_display(t);
  return;
 }
 if(t->escape==2){
  unsigned k=t->param_count-1;
  if(b=='?'&&k==0&&!t->params[0]&&!t->private_mode)t->private_mode=1;
  else if(b>='0'&&b<='9'){
   if(t->params[k]>999)t->bad=1;else t->params[k]=(uint16_t)(t->params[k]*10+b-'0');
  }else if(b==';'){if(t->param_count==4)t->bad=1;else ++t->param_count;}
  else if(b>=0x40&&b<=0x7e){t->escape=0;csi(t,b);}
  else t->bad=1;
  return;
 }
 if((b>=0x81&&b<=0x9f)||(b>=0xe0&&b<=0xfc))t->pending=b;
 else if(b>=0xfd||b==0x80||b==0xa0)glyph(t,'?',1);
 else glyph(t,b,1);
}
int fx_surface_begin(struct fx_system *s,fx_handle h,unsigned color)
{
 struct fx_slot *p=lookup(s,h);if(!p||color>255)return FX_INVALID;
 struct fx_terminal *t=&p->terminal;
 if(t->cursor)damage(t,t->x?t->x-1:0,t->y,t->x?3:2,1);
 t->color=(uint8_t)color;t->cursor=0;t->x=t->y=t->wrap=t->pending=t->escape=0;
 t->param_count=t->private_mode=t->bad=0;return FX_OK;
}
int fx_surface_clear(struct fx_system *s,fx_handle h,unsigned color)
{
 int result=fx_surface_begin(s,h,color);if(result)return result;
 clear(&lookup(s,h)->terminal);return FX_OK;
}
int fx_surface_row(struct fx_system *s,fx_handle h,unsigned row,const uint8_t *text,unsigned bytes,unsigned width,unsigned color)
{
 struct fx_slot *p=lookup(s,h);unsigned at=0,col=0,changed=width,tail=0;
 if(!p||(!text&&bytes)||bytes>512||row>=p->terminal.rows||width>p->terminal.cols||color>255)return FX_INVALID;
 if(!width)return FX_OK;
 struct fx_terminal *t=&p->terminal;struct fx_cell *out=t->cells+row*FX_MAX_COLS;
 struct fx_cell empty={' ',(uint8_t)color,0};
 if(width<t->cols&&out[width].wide==FX_WIDE_TAIL)++changed;
 {unsigned first=changed,last=0;
  while(col<changed){
   struct fx_cell cell=empty;
   if(tail){cell.glyph=(uint16_t)tail;cell.wide=FX_WIDE_TAIL;tail=0;}
   else if(col<width&&at<bytes){
    unsigned code=text[at++],wide=(code>=0x81&&code<=0x9f)||(code>=0xe0&&code<=0xfc);
    if(wide){
     if(at==bytes||text[at]<0x40||text[at]>0xfc||text[at]==0x7f){code='?';wide=0;}
     else if(col+2>width){at=bytes;code=' ';wide=0;}
     else{code=(code<<8)|text[at++];tail=code;}
    }else if(code<32||code==127)code='.';
    cell.glyph=(uint16_t)code;cell.wide=wide?FX_WIDE_LEAD:0;
   }
   if(out[col].glyph!=cell.glyph||out[col].color!=cell.color||out[col].wide!=cell.wide){
    out[col]=cell;if(first==changed)first=col;last=col+1;
   }
   ++col;
  }
  if(last)damage(t,first,row,last-first,1);
 }
 return FX_OK;
}
int fx_write(struct fx_system *s,fx_handle h,const uint8_t *data,unsigned length)
{
 struct fx_slot *p=lookup(s,h);struct fx_terminal *t;unsigned i;
 if(!p||(!data&&length))return FX_INVALID;
 t=&p->terminal;if(t->cursor)damage(t,t->x,t->y,1,1);
 for(i=0;i<length;++i)feed(t,data[i]);
 if(t->cursor)damage(t,t->x,t->y,1,1);
 return FX_OK;
}
int fx_input(struct fx_system *s,fx_handle h,const uint8_t *data,unsigned length)
{
 struct fx_slot *p=lookup(s,h);unsigned i;
 if(!p||(!data&&length))return FX_INVALID;
 if(length>(unsigned)(FX_INPUT_BYTES-p->terminal.count))return FX_FULL;
 for(i=0;i<length;++i)p->terminal.input[(p->terminal.head+p->terminal.count+i)%FX_INPUT_BYTES]=data[i];
 p->terminal.count+=length;return FX_OK;
}
int fx_key(struct fx_system *s,uint8_t b){return fx_input(s,s->focus,&b,1);}
int fx_read_input(struct fx_system *s,fx_handle h,uint8_t *data,unsigned capacity)
{
 struct fx_slot *p=lookup(s,h);unsigned n,i;
 if(!p||(!data&&capacity))return FX_INVALID;
 n=p->terminal.count;if(n>capacity)n=capacity;
 for(i=0;i<n;++i)data[i]=p->terminal.input[(p->terminal.head+i)%FX_INPUT_BYTES];
 p->terminal.head=(p->terminal.head+n)%FX_INPUT_BYTES;p->terminal.count-=n;return (int)n;
}
int fx_take_damage(struct fx_system *s,fx_handle h,struct fx_damage *out)
{
 struct fx_slot *p=lookup(s,h);
 if(!p||!out)return FX_INVALID;
 *out=p->terminal.damage;memset(&p->terminal.damage,0,sizeof p->terminal.damage);
 return out->w?1:0;
}
