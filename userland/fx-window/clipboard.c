/* SPDX-License-Identifier: MIT */
#include "clipboard.h"
static const struct fx_cell *cell(const struct fx_terminal *t,unsigned at)
{return t->cells+(at/t->cols)*FX_MAX_COLS+at%t->cols;}
int fxclip_copy(struct fxclip *out,const struct fx_terminal *t,unsigned ax,unsigned ay,unsigned bx,unsigned by)
{
 unsigned first,last,n=0;
 if(!out||!t||!t->cols||!t->rows||t->cols>FX_MAX_COLS||t->rows>FX_MAX_ROWS||
    ax>=t->cols||bx>=t->cols||ay>=t->rows||by>=t->rows)return FX_INVALID;
 first=ay*t->cols+ax;last=by*t->cols+bx;
 if(first>last){unsigned swap=first;first=last;last=swap;}
 if(cell(t,first)->wide==FX_WIDE_TAIL&&first%t->cols&&cell(t,first-1)->wide==FX_WIDE_LEAD)--first;
 if(cell(t,last)->wide==FX_WIDE_LEAD&&last%t->cols+1<t->cols&&cell(t,last+1)->wide==FX_WIDE_TAIL)++last;
 for(unsigned row=first/t->cols;row<=last/t->cols;++row){
  unsigned start=row==first/t->cols?first:row*t->cols;
  unsigned end=row==last/t->cols?last+1:(row+1)*t->cols;
  while(end>start&&cell(t,end-1)->wide==0&&cell(t,end-1)->glyph<=32)--end;
  for(unsigned at=start;at<end;++at){
   const struct fx_cell *c=cell(t,at);
   if(c->wide==FX_WIDE_TAIL)continue;
   if(c->wide==FX_WIDE_LEAD){
    if(at+1<end&&cell(t,at+1)->wide==FX_WIDE_TAIL){out->bytes[n++]=(unsigned char)(c->glyph>>8);out->bytes[n++]=(unsigned char)c->glyph;}
    else out->bytes[n++]=' ';
   }else out->bytes[n++]=c->glyph>=32&&c->glyph<127?(unsigned char)c->glyph:
                           c->glyph>=0xa1&&c->glyph<=0xdf?(unsigned char)c->glyph:' ';
  }
  if(row<last/t->cols)out->bytes[n++]='\r';
 }
 out->length=n;return FX_OK;
}
