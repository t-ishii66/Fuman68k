/* SPDX-License-Identifier: MIT. Shared host/MC68000 acceptance cases. */
#ifndef FX_TERMINAL_CASES_H
#define FX_TERMINAL_CASES_H
#include "../userland/fx-window/terminal.h"
#include <string.h>
#define FX_CHECK(x) do { if(!(x))return __LINE__; } while(0)
static struct fx_system fx_test_a,fx_test_b;
static int fx_terminal_cases(void)
{
 struct fx_system *s=&fx_test_a;fx_handle a,b,c,handles[FX_MAX_TERMINALS];
 const struct fx_terminal *t;struct fx_damage d;uint8_t bytes[FX_INPUT_BYTES],out[FX_INPUT_BYTES];
 unsigned i,j,seed=0x12345;uint8_t sequence[96];
 fx_initialize(s);FX_CHECK(!fx_open(s,1,2)&&!fx_open(s,81,2)&&!fx_open(s,10,0));
 a=fx_open(s,10,3);b=fx_open(s,10,3);FX_CHECK(a&&b&&a!=b&&s->focus==a);
 FX_CHECK(fx_take_damage(s,a,&d)==1&&d.w==10&&d.h==3);
 FX_CHECK(fx_take_damage(s,a,&d)==0);
 FX_CHECK(fx_write(s,a,(const uint8_t *)"ONE",3)==0);
 FX_CHECK(fx_view(s,a)->cells[0].glyph=='O'&&fx_view(s,b)->cells[0].glyph==' ');
 FX_CHECK(fx_focus(s,b)==0&&fx_key(s,'b')==0);
 FX_CHECK(fx_read_input(s,a,out,sizeof out)==0&&fx_read_input(s,b,out,sizeof out)==1&&out[0]=='b');
 for(i=0;i<sizeof bytes;++i)bytes[i]=(uint8_t)i;
 FX_CHECK(fx_input(s,a,bytes,sizeof bytes)==0&&fx_input(s,a,bytes,1)==FX_FULL);
 FX_CHECK(fx_read_input(s,a,out,19)==19&&!memcmp(out,bytes,19));
 FX_CHECK(fx_input(s,a,bytes,19)==0&&fx_read_input(s,a,out,256)==256);
 FX_CHECK(!memcmp(out,bytes+19,237)&&!memcmp(out+237,bytes,19));
 FX_CHECK(fx_input(s,a,0,1)==FX_INVALID&&fx_write(s,a,0,1)==FX_INVALID);
 FX_CHECK(fx_write(s,a,(const uint8_t *)"\033[2J\033[1;1H",10)==0);
 {const uint8_t lead[]={0x82},trail[]={0xa0};
  FX_CHECK(fx_write(s,a,lead,1)==0&&fx_view(s,a)->pending==0x82);
  FX_CHECK(fx_write(s,b,(const uint8_t *)"ASCII",5)==0&&!fx_view(s,b)->pending);
  FX_CHECK(fx_write(s,a,trail,1)==0);t=fx_view(s,a);
  FX_CHECK(t->cells[0].glyph==0x82a0&&t->cells[0].wide==FX_WIDE_LEAD&&t->cells[1].wide==FX_WIDE_TAIL);
 }
 FX_CHECK(fx_write(s,a,(const uint8_t *)"\033[1;2HX",7)==0);t=fx_view(s,a);
 FX_CHECK(t->cells[0].glyph==' '&&t->cells[0].wide==0&&t->cells[1].glyph=='X'&&!t->cells[1].wide);
 {const uint8_t invalid[]={0x82,'\r','Z'};FX_CHECK(fx_write(s,a,invalid,sizeof invalid)==0);FX_CHECK(fx_view(s,a)->cells[0].glyph=='Z');}
 FX_CHECK(fx_write(s,a,(const uint8_t *)"\033[31;44mR\033[?25l",15)==0);
 t=fx_view(s,a);FX_CHECK(t->cells[t->y*FX_MAX_COLS+t->x-1].color==0x41&&!t->cursor);
 FX_CHECK(fx_write(s,a,(const uint8_t *)"\033[9999;9999H",12)==0);t=fx_view(s,a);
 FX_CHECK(t->x==9&&t->y==2);
 {const uint8_t pair[]={0x82,0xa0};FX_CHECK(fx_write(s,a,pair,2)==0);t=fx_view(s,a);
  FX_CHECK(t->cells[2*FX_MAX_COLS].wide==FX_WIDE_LEAD&&t->cells[2*FX_MAX_COLS+1].wide==FX_WIDE_TAIL);}
 FX_CHECK(fx_take_damage(s,a,&d)==1&&d.x+d.w<=10&&d.y+d.h<=3);
 FX_CHECK(fx_close(s,a)==0&&!fx_view(s,a)&&fx_write(s,a,bytes,1)==FX_INVALID);
 c=fx_open(s,10,3);FX_CHECK(c&&c!=a&&fx_input(s,a,bytes,1)==FX_INVALID&&fx_focus(s,a)==FX_INVALID);
 FX_CHECK(fx_view(s,c)->count==0&&fx_view(s,c)->cells[0].glyph==' ');
 FX_CHECK(fx_close(s,b)==0&&s->focus==c&&fx_close(s,b)==FX_INVALID);
 fx_initialize(s);for(i=0;i<FX_MAX_TERMINALS;++i){handles[i]=fx_open(s,4,2);FX_CHECK(handles[i]);}
 FX_CHECK(!fx_open(s,4,2));for(i=0;i<FX_MAX_TERMINALS;++i)FX_CHECK(fx_close(s,handles[i])==0);
 FX_CHECK(!s->focus&&fx_key(s,'x')==FX_INVALID);
 s->slot[0].generation=65535;a=fx_open(s,4,2);FX_CHECK((a&65535)==1&&fx_close(s,a)==0);
 FX_CHECK(s->slot[0].retired);b=fx_open(s,4,2);FX_CHECK((b&65535)==2&&!fx_view(s,a));
 /* Line wrap, scrolling, erase and malformed/partitioned byte-stream guards. */
 fx_initialize(s);a=fx_open(s,4,2);
 FX_CHECK(fx_write(s,a,(const uint8_t *)"abcdE\r\nF",8)==0);t=fx_view(s,a);
 FX_CHECK(t->cells[0].glyph=='E'&&t->cells[FX_MAX_COLS].glyph=='F');
 /* Human terminal addressing and whole-line edits used by Vim3 x68. */
 fx_initialize(s);a=fx_open(s,6,4);
 {const char rows[]="\033[1;1HA\033[2;1HB\033[3;1HC\033[4;1HD";
  FX_CHECK(fx_write(s,a,(const uint8_t *)rows,sizeof rows-1)==0);}
 {const uint8_t address[]={27,'=',33},column[]={34,'X'};
  FX_CHECK(fx_write(s,a,address,sizeof address)==0);
  FX_CHECK(fx_write(s,a,column,sizeof column)==0);t=fx_view(s,a);
  FX_CHECK(t->x==3&&t->y==1&&t->cells[FX_MAX_COLS+2].glyph=='X');}
 {const char insert[]="\033[2L",remove[]="\033[M";
  FX_CHECK(fx_write(s,a,(const uint8_t *)insert,sizeof insert-1)==0);t=fx_view(s,a);
  FX_CHECK(t->cells[0].glyph=='A'&&t->cells[FX_MAX_COLS].glyph==' '&&
           t->cells[2*FX_MAX_COLS].glyph==' '&&t->cells[3*FX_MAX_COLS].glyph=='B');
  FX_CHECK(fx_write(s,a,(const uint8_t *)remove,sizeof remove-1)==0);t=fx_view(s,a);
  FX_CHECK(t->cells[2*FX_MAX_COLS].glyph=='B'&&t->cells[2*FX_MAX_COLS+2].glyph=='X'&&
           t->cells[3*FX_MAX_COLS].glyph==' ');}
 {const uint8_t reverse[]={27,'M',27,'M'};
  FX_CHECK(fx_write(s,a,reverse,sizeof reverse)==0);t=fx_view(s,a);
  FX_CHECK(t->y==0&&t->cells[0].glyph==' '&&t->cells[FX_MAX_COLS].glyph=='A'&&
           t->cells[3*FX_MAX_COLS].glyph=='B');}
 {const char huge[]="\033[1;1H\033[9999L\033[1mQ\033[22mR";
  FX_CHECK(fx_write(s,a,(const uint8_t *)huge,sizeof huge-1)==0);t=fx_view(s,a);
  FX_CHECK(t->cells[0].color==15&&t->cells[1].color==7&&t->cells[3*FX_MAX_COLS].glyph==' ');}
 {const uint8_t clear_screen[]={26};
  FX_CHECK(fx_write(s,a,clear_screen,sizeof clear_screen)==0);t=fx_view(s,a);
  FX_CHECK(t->x==0&&t->y==0);
  for(j=0;j<t->rows;++j)for(i=0;i<t->cols;++i)FX_CHECK(t->cells[j*FX_MAX_COLS+i].glyph==' ');}
 for(i=0;i<100;++i){
  fx_initialize(s);fx_initialize(&fx_test_b);a=fx_open(s,8,4);b=fx_open(&fx_test_b,8,4);
  for(j=0;j<sizeof sequence;++j){seed=seed*1664525U+1013904223U;sequence[j]=(uint8_t)(seed>>24);}
  FX_CHECK(fx_write(s,a,sequence,sizeof sequence)==0);
  for(j=0;j<sizeof sequence;++j)FX_CHECK(fx_write(&fx_test_b,b,sequence+j,1)==0);
  t=fx_view(s,a);FX_CHECK(t->x<t->cols&&t->y<t->rows);
  /* Damage may include additional cursor positions for separately submitted chunks. */
  memset(&s->slot[0].terminal.damage,0,sizeof d);memset(&fx_test_b.slot[0].terminal.damage,0,sizeof d);
  FX_CHECK(!memcmp(t,fx_view(&fx_test_b,b),sizeof *t));
  for(j=0;j<t->rows*t->cols;++j){unsigned x=j%t->cols,y=j/t->cols;const struct fx_cell *cell=&t->cells[y*FX_MAX_COLS+x];
   if(cell->wide==FX_WIDE_LEAD)FX_CHECK(x+1<t->cols&&cell[1].wide==FX_WIDE_TAIL&&cell[1].glyph==cell->glyph);
   if(cell->wide==FX_WIDE_TAIL)FX_CHECK(x&&cell[-1].wide==FX_WIDE_LEAD&&cell[-1].glyph==cell->glyph);
  }
 }
 return 0;
}
#undef FX_CHECK
#endif
