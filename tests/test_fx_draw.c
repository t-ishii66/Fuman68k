/* SPDX-License-Identifier: MIT
 * Checked pixel backend: bounds, clipped overlap, Shift-JIS and small damage. */
#include "draw.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
void fxd_test_cull_hidden(int enabled);
static unsigned reference_render(struct fxd_display *d,const struct fxw_manager *m,const struct fx_system *s)
{
 unsigned result;fxd_test_cull_hidden(0);result=fxd_render(d,m,s);fxd_test_cull_hidden(1);return result;
}
static unsigned char pixels[FXL_SCREEN_WIDTH*FXL_SCREEN_HEIGHT];
static int cx,cy,cw,ch;
static unsigned fills,glyphs,wide_glyphs,begins,ends,scrolls,scroll_up,scroll_down,scroll_failed;
static int scroll_fail,copy_fail;
static unsigned copies,copy_attempts,copy_failed;
static unsigned filled_pixels;
static unsigned narrow_scrolls,right_edge_scrolls;
static int watched_x=-1,watched_y=-1;static unsigned watched_code;
void fxp_begin_draw(void){++begins;}
void fxp_end_draw(void){++ends;}
void fxp_clip(int x,int y,int w,int h)
{assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=FXL_SCREEN_WIDTH&&y+h<=FXL_SCREEN_HEIGHT);cx=x;cy=y;cw=w;ch=h;}
static void put(int x,int y,unsigned color)
{
 assert(color<16);
 if(x>=cx&&y>=cy&&x<cx+cw&&y<cy+ch){assert(x>=0&&y>=0&&x<FXL_SCREEN_WIDTH&&y<FXL_SCREEN_HEIGHT);pixels[y*FXL_SCREEN_WIDTH+x]=(unsigned char)color;}
}
void fxp_fill(int x,int y,int w,int h,unsigned color)
{
 int i,j;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=FXL_SCREEN_WIDTH&&y+h<=FXL_SCREEN_HEIGHT);++fills;
 filled_pixels+=(unsigned)w*(unsigned)h;
 for(j=y;j<y+h;++j)for(i=x;i<x+w;++i)put(i,j,color);
}
void fxp_glyph(int x,int y,uint16_t code,unsigned fg,unsigned bg,int wide)
{
 int i,j,width=wide?16:8;assert(x>=0&&y>=0&&x+width<=FXL_SCREEN_WIDTH&&y+16<=FXL_SCREEN_HEIGHT);
 assert(code<=255 || wide);if(x==watched_x&&y==watched_y)watched_code=code;++glyphs;if(wide)++wide_glyphs;
 for(j=0;j<16;++j)for(i=0;i<width;++i)put(x+i,y+j,code==' '?bg:((((unsigned)code>>((i+j*3)%16))^(unsigned)(i*7+j*11))&1U?fg:bg));
}
void fxp_glyph_pair(int x,int y,unsigned first,unsigned second,unsigned fg,unsigned bg)
{fxp_glyph(x,y,(uint16_t)first,fg,bg,0);fxp_glyph(x+8,y,(uint16_t)second,fg,bg,0);}
int fxp_scroll(int x,int y,int w,int h,int dy)
{
 int row;if(scroll_fail){++scroll_failed;return 0;}
 assert(x>=0&&y>=0&&x+w<=FXL_SCREEN_WIDTH&&y+h<=FXL_SCREEN_HEIGHT&&dy&&dy<h&&dy> -h);
 ++scrolls;if(w<480)++narrow_scrolls;if(x+w>=495)++right_edge_scrolls;
 if(dy<0)++scroll_up;else ++scroll_down;
 if(dy<0)for(row=0;row<h+dy;++row)memmove(pixels+(y+row)*FXL_SCREEN_WIDTH+x,pixels+(y+row-dy)*FXL_SCREEN_WIDTH+x,(unsigned)w);
 else for(row=h-1;row>=dy;--row)memmove(pixels+(y+row)*FXL_SCREEN_WIDTH+x,pixels+(y+row-dy)*FXL_SCREEN_WIDTH+x,(unsigned)w);
 return 1;
}
int fxp_copy(int sx,int sy,int w,int h,int dx,int dy)
{
 int row;++copy_attempts;
 if(copy_fail){++copy_failed;return 0;}
 assert(sx>=0&&sy>=0&&dx>=0&&dy>=0&&w>0&&h>0&&sx+w<=FXL_SCREEN_WIDTH&&dx+w<=FXL_SCREEN_WIDTH&&sy+h<=FXL_SCREEN_HEIGHT&&dy+h<=FXL_SCREEN_HEIGHT);
 assert(sx>=cx&&sy>=cy&&sx+w<=cx+cw&&sy+h<=cy+ch&&dx>=cx&&dy>=cy&&dx+w<=cx+cw&&dy+h<=cy+ch);
 if(dy>sy)for(row=h-1;row>=0;--row)memmove(pixels+(dy+row)*FXL_SCREEN_WIDTH+dx,pixels+(sy+row)*FXL_SCREEN_WIDTH+sx,(unsigned)w);
 else for(row=0;row<h;++row)memmove(pixels+(dy+row)*FXL_SCREEN_WIDTH+dx,pixels+(sy+row)*FXL_SCREEN_WIDTH+sx,(unsigned)w);
 ++copies;return 1;
}
static void window_damage(struct fxd_display *d,struct fxw_manager *m)
{struct fxw_rect r;if(fxw_take_damage(m,&r)>0)fxd_damage(d,&r);}
static void cache_comparison(int browser)
{
 static struct fxd_display fast,reference;static struct fx_system sys;
 static unsigned char expected[FXL_SCREEN_WIDTH*FXL_SCREEN_HEIGHT],actual[FXL_SCREEN_WIDTH*FXL_SCREEN_HEIGHT];
 struct fxw_manager manager;struct fx_damage dirty;struct fxw_rect rect;
 fx_handle term;fxw_handle win,cover=0;unsigned round,row,before_scroll;char text[100];
 fx_initialize(&sys);assert(!fxw_initialize(&manager,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT));term=fx_open(&sys,60,20);assert(term);
 /* A lower window must never be repainted through the opaque top client. */
 assert(fxw_open(&manager,(struct fxw_rect){8,80,490,370},"underlying window",0));
 win=fxw_open(&manager,(struct fxw_rect){15,90,484,344},"cache",term);assert(win);
 fxd_initialize(&fast);fxd_initialize(&reference);
 if(browser){fxd_browser_window(&fast,&manager,term);fxd_browser(&reference,term);}
 memset(pixels,0,sizeof pixels);
 for(row=0;row<20;++row){int n=snprintf(text,sizeof text,"\x1b[%u;1HRow%02u \x1b[44m\x82\xa0\x1b[0m",row+1,row);assert(!fx_write(&sys,term,(const uint8_t *)text,(unsigned)n));}
 assert(!fx_write(&sys,term,(const uint8_t *)"\x1b[10;60H",8));
 assert(fxd_render(&fast,&manager,&sys));memcpy(actual,pixels,sizeof actual);
 memset(pixels,0,sizeof pixels);assert(reference_render(&reference,&manager,&sys));memcpy(expected,pixels,sizeof expected);
 assert(!memcmp(actual,expected,sizeof actual));before_scroll=scrolls;
 for(round=0;round<23;++round){
  const char *change;
  /* Up/down, text changed before scroll, colored SJIS, cursor on trailing
   * half, and copy-failure fallback all compare against full repaint. */
  if(round==0)change="\x1b[20;1Hnew bottom\r\n";
  else if(round==1)change="\x1b[1;1H\x1bM";
  else if(round==2)change="\x1b[20;1H\x1b[42m\x82\xa0tail\x1b[0m\r\n";
  else if(round==3)change="\x1b[10;10H\x82\xa0\x1b[10;11H\x1b[?25h";
  else if(round==4)change="\x1b[20;1Hfailed copy\r\n";
  else if(round==5)change="\x1b[20;1Hscroll again\r\n";
  else if(round==12)change="\x1b[?25l\x1b[9;3H";
  else if(round==13)change="\x1b[10;9H";
  else if(round==14)change="\x1b[?25h";
  else if(round==15)change="\x1b[15;60H\x1b[44m \x1b[0m\x1b[20;1Hright background\r\n";
  else if(round==16)change="\x1b[20;1Hretain background\r\n";
  else if(round==17)change="\x1b[10;59H\x82\xa0\x1b[20;1Hwide right\r\n";
  else if(round==18)change="\x1b[1;1H\x1bM";
  else if(round==19)change="\x1b[20;1H\x1b[45mold exposed colored text\x1b[0m";
  else if(round==20)change="\x1b[20;1Hnew text much longer than prior sparse row, with END\r\n";
  else if(round==21)change="\x1b[20;1H\x1b[0K\r\n";
  else if(round==22)change="\x1b[1;1H\x1bM";
  else change="\x1b[20;1Hnext\r\n";
  assert(!fx_write(&sys,term,(const uint8_t *)change,(unsigned)strlen(change)));
  (void)fx_take_damage(&sys,term,&dirty);dirty=(struct fx_damage){0,0,60,20};
  if(round==6){cover=fxw_open(&manager,(struct fxw_rect){20,110,70,70},"cover",0);assert(cover);}
  if(round==7){assert(!fxw_move(&manager,cover,300,110));}
  if(round==8){assert(!fxw_close(&manager,cover));}
  if(round==9){assert(!fxw_move(&manager,win,13,88));}
  memcpy(pixels,actual,sizeof actual);
  if(fxw_take_damage(&manager,&rect)>0)fxd_damage(&fast,&rect);
  if(round==11){struct fxw_rect conflict={17,115,8,16};fxd_damage(&fast,&conflict);}
  fxd_terminal_damage(&fast,&manager,term,&dirty);
  if(round==10){struct fxw_rect conflict={17,115,8,16};fxd_damage(&fast,&conflict);}
  if(round==2){fxd_status(&fast,"separate",(const unsigned char *)"",-1);fxd_status(&reference,"separate",(const unsigned char *)"",-1);}
  scroll_fail=round==4;
  (void)fxd_render(&fast,&manager,&sys);scroll_fail=0;memcpy(actual,pixels,sizeof actual);
  memset(pixels,0,sizeof pixels);fxd_invalidate(&reference);assert(reference_render(&reference,&manager,&sys));
  memcpy(expected,pixels,sizeof expected);assert(!memcmp(actual,expected,sizeof actual));
  if(round==13){unsigned idle;for(idle=0;idle<20;++idle)assert(!fxd_render(&fast,&manager,&sys));}
 }
 if(browser)assert(scrolls==before_scroll);
 else assert(scrolls>before_scroll&&scroll_up&&scroll_down&&scroll_failed&&narrow_scrolls&&right_edge_scrolls);
}
static void move_comparison(int small)
{
 static struct fxd_display fast,reference;static struct fx_system sys;
 static unsigned char actual[FXL_SCREEN_WIDTH*FXL_SCREEN_HEIGHT];
 static const int32_t targets[][2]={{15,97},{13,95},{16,96},{14,98},{28,148},{INT_MIN,INT_MAX},{INT_MAX,INT_MIN}};
 unsigned mode,row,before_copies,before_attempts,before_fills,before_glyphs;char line[96];
 for(mode=0;mode<20;++mode){
  struct fxw_manager manager,expected,normalized;struct fx_damage ignored;
  struct fxw_rect r={14,96,small?84:484,small?72:344};
  fx_handle term,lower_term;fxw_handle win,lower,requested;int32_t x,y;int status,expect_copy;
  fx_initialize(&sys);assert(!fxw_initialize(&manager,FXL_SCREEN_WIDTH,mode==19?FXL_SCREEN_HEIGHT:FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT));
  lower_term=fx_open(&sys,20,8);assert(lower_term);
  lower=fxw_open(&manager,(struct fxw_rect){2,60,164,152},"lower window",lower_term);assert(lower);
  {const unsigned char text[]="\x1b[42mLOWER \x82\xa0";assert(!fx_write(&sys,lower_term,text,sizeof text-1));}
  term=fx_open(&sys,small?10:60,small?3:20);assert(term);
  win=fxw_open(&manager,r,"move unchanged pixels",term);assert(win);requested=win;
  for(row=0;row<(small?3U:20U);++row){
   int n=snprintf(line,sizeof line,"\x1b[%u;1H\x1b[44mR%02u \x82\xa0\x1b[0m tail",row+1,row);
   assert(n>0&&(unsigned)n<sizeof line);assert(!fx_write(&sys,term,(const uint8_t *)line,(unsigned)n));
  }
  assert(!fx_write(&sys,term,(const uint8_t *)"\x1b[2;6H",6)); /* cursor on the SJIS trailing half */
  (void)fx_take_damage(&sys,term,&ignored);(void)fx_take_damage(&sys,lower_term,&ignored);
  fxd_initialize(&fast);fxd_initialize(&reference);memset(pixels,0,sizeof pixels);
  window_damage(&fast,&manager);assert(fxd_render(&fast,&manager,&sys));
  assert(fast.cache_valid&&!manager.damage.w&&!fast.damage_count);
  x=mode<7?targets[mode][0]:r.x+1;y=mode<7?targets[mode][1]:r.y+1;
  if(small&&mode==4){x=300;y=300;} /* disjoint source/destination */
  expect_copy=mode<7;
  if(mode==7){x=r.x;y=r.y;} /* no-op */
  else if(mode==8)copy_fail=1;
  else if(mode==9){const char change[]="\x1b[1;1HCHANGED";assert(!fx_write(&sys,term,(const uint8_t *)change,sizeof change-1));}
  else if(mode==10){const char change[]="\x1b[3;2H";assert(!fx_write(&sys,term,(const uint8_t *)change,sizeof change-1));}
  else if(mode==11){struct fx_damage pending={0,0,(uint16_t)(small?10:60),(uint16_t)(small?3:20)};
   fxd_terminal_damage(&fast,&manager,term,&pending);assert(fast.pending);
  }else if(mode==12){fxd_status(&fast,"existing status damage",0,-1);fxd_status(&reference,"existing status damage",0,-1);}
  else if(mode==13)assert(!fxw_title(&manager,win,"new title"));
  else if(mode==14)assert(!fxw_focus(&manager,lower));
  else if(mode==15)fast.cache_valid=0;
  else if(mode==16)fast.valid=0;
  else if(mode==17){assert(!fxw_close(&manager,win));assert(fxw_open(&manager,r,"new generation",term)!=win);}
  else if(mode==18)assert(!fxw_minimize(&manager,win));
  else if(mode==19)y=INT_MAX; /* destination overlaps the reserved status area */
  expected=manager;status=fxw_move(&expected,requested,x,y);
  before_copies=copies;before_attempts=copy_attempts;before_fills=fills;before_glyphs=glyphs;
  assert(fxd_move_window(&fast,&manager,&sys,requested,x,y)==status);copy_fail=0;
  /* Only the move's damage acknowledgement can differ from the ordinary API. */
  assert(fills==before_fills&&glyphs==before_glyphs); /* move never runs compositor */
  if(!expect_copy)assert(!memcmp(&manager,&expected,sizeof expected));
  normalized=manager;normalized.damage=expected.damage;assert(!memcmp(&normalized,&expected,sizeof expected));
  assert(copies-before_copies==(unsigned)expect_copy);
  assert(copy_attempts-before_attempts==(unsigned)(expect_copy||mode==8));
  if(expect_copy)assert(!manager.damage.w); /* successful copy acknowledged self damage */
  window_damage(&fast,&manager);(void)fxd_render(&fast,&manager,&sys);memcpy(actual,pixels,sizeof actual);
  memset(pixels,0,sizeof pixels);fxd_invalidate(&reference);assert(reference_render(&reference,&manager,&sys));
  assert(!memcmp(actual,pixels,sizeof actual));
 }
 assert(copy_failed);
}
/* Exercise the configured right edge itself, including the extra columns in
 * the 768-pixel build; fixed 512-era scenes alone cannot detect bad strides. */
static void screen_edge_comparison(void)
{
 static struct fxd_display fast,reference;static struct fx_system sys;
 static unsigned char actual[FXL_SCREEN_WIDTH*FXL_SCREEN_HEIGHT];
 struct fxw_manager manager;struct fx_damage dirty;fx_handle term;fxw_handle win;
 struct fxw_rect edge={FXL_SCREEN_WIDTH-1,70,1,80};unsigned before;
 const unsigned char text[]="rightedge\r\nline two";
 const unsigned char wide[]="\x1b[1;9H\x82\xa0";
 fx_initialize(&sys);
 assert(!fxw_initialize(&manager,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT));
 term=fx_open(&sys,10,3);assert(term);
 win=fxw_open(&manager,(struct fxw_rect){FXL_SCREEN_WIDTH-90,72,84,72},"right edge",term);assert(win);
 assert(!fx_write(&sys,term,text,sizeof text-1));(void)fx_take_damage(&sys,term,&dirty);
 fxd_initialize(&fast);fxd_initialize(&reference);memset(pixels,0,sizeof pixels);
 window_damage(&fast,&manager);assert(fxd_render(&fast,&manager,&sys));
 before=copies;
 assert(!fxd_move_window(&fast,&manager,&sys,win,FXL_SCREEN_WIDTH-84,74));
 assert(copies==before+1);window_damage(&fast,&manager);assert(fxd_render(&fast,&manager,&sys));
 memcpy(actual,pixels,sizeof actual);memset(pixels,0,sizeof pixels);
 assert(reference_render(&reference,&manager,&sys));assert(!memcmp(actual,pixels,sizeof actual));
 memcpy(pixels,actual,sizeof actual);
 assert(!fx_write(&sys,term,wide,sizeof wide-1));assert(fx_take_damage(&sys,term,&dirty)>0);
 fxd_terminal_damage(&fast,&manager,term,&dirty);assert(fxd_render(&fast,&manager,&sys));
 memcpy(actual,pixels,sizeof actual);memset(pixels,0,sizeof pixels);fxd_invalidate(&reference);
 assert(reference_render(&reference,&manager,&sys));assert(!memcmp(actual,pixels,sizeof actual));
 memcpy(pixels,actual,sizeof actual);fxd_damage(&fast,&edge);assert(fxd_render(&fast,&manager,&sys));
 memcpy(actual,pixels,sizeof actual);memset(pixels,0,sizeof pixels);fxd_invalidate(&reference);
 assert(reference_render(&reference,&manager,&sys));assert(!memcmp(actual,pixels,sizeof actual));
}
/* Independent endpoint-based oracle for the public arbitrary-int32 damage
 * boundary; production uses unsigned distances instead of int64 arithmetic. */
static void extreme_damage_comparison(void)
{
 static const int32_t starts[]={INT_MIN,INT_MIN+1,-FXL_SCREEN_WIDTH-1,-FXL_SCREEN_WIDTH,-FXL_SCREEN_HEIGHT-1,-FXL_SCREEN_HEIGHT,-1,0,1,FXL_SCREEN_HEIGHT-1,FXL_SCREEN_HEIGHT,FXL_SCREEN_WIDTH-1,FXL_SCREEN_WIDTH,INT_MAX-1,INT_MAX};
 static const int32_t sizes[]={INT_MIN,-1,0,1,2,FXL_SCREEN_HEIGHT-1,FXL_SCREEN_HEIGHT,FXL_SCREEN_WIDTH-1,FXL_SCREEN_WIDTH,INT_MAX};
 static struct fxd_display display;
 unsigned xi,yi,wi,hi;
 for(xi=0;xi<sizeof starts/sizeof *starts;++xi)
  for(yi=0;yi<sizeof starts/sizeof *starts;++yi)
   for(wi=0;wi<sizeof sizes/sizeof *sizes;++wi)
    for(hi=0;hi<sizeof sizes/sizeof *sizes;++hi){
     struct fxw_rect r={starts[xi],starts[yi],sizes[wi],sizes[hi]};
     int64_t left=r.x,top=r.y,right=left+r.w,bottom=top+r.h;int visible;
     if(left<0)left=0;if(top<0)top=0;
     if(right>FXL_SCREEN_WIDTH)right=FXL_SCREEN_WIDTH;if(bottom>FXL_SCREEN_HEIGHT)bottom=FXL_SCREEN_HEIGHT;
     visible=r.w>0&&r.h>0&&right>left&&bottom>top;
     fxd_initialize(&display);fxd_damage(&display,&r);
     assert(display.damage_count==(unsigned)visible);
     if(visible){const struct fxw_rect *got=display.damage;
      assert(got->x==left&&got->y==top&&got->w==right-left&&got->h==bottom-top);
     }
    }
}
static void hidden_window_comparison(void)
{
 static struct fxd_display fast,reference;static struct fx_system sys;
 static unsigned char expected[FXL_SCREEN_WIDTH*FXL_SCREEN_HEIGHT];
 struct fxw_manager manager;fx_handle lower,upper;unsigned before,after;
 fx_initialize(&sys);fxw_initialize(&manager,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT);
 lower=fx_open(&sys,60,20);upper=fx_open(&sys,60,20);assert(lower&&upper);
 for(unsigned row=0;row<20;++row)
  assert(!fx_surface_row(&sys,lower,row,(const uint8_t *)"HIDDEN TEXT \x82\xa0",14,60,7));
 assert(fxw_open(&manager,(struct fxw_rect){14,96,484,344},"hidden",lower));
 assert(fxw_open(&manager,(struct fxw_rect){14,96,484,344},"opaque",upper));
 fxd_initialize(&fast);fxd_initialize(&reference);memset(pixels,0,sizeof pixels);
 before=reference_render(&reference,&manager,&sys);memcpy(expected,pixels,sizeof pixels);
 memset(pixels,0,sizeof pixels);after=fxd_render(&fast,&manager,&sys);
 assert(!memcmp(expected,pixels,sizeof pixels)&&after*2<before);
 printf("PASS opaque window culling: primitives %u -> %u, identical pixels\n",before,after);
 for(unsigned scene=0;scene<3;++scene){
  fxw_initialize(&manager,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT);
  for(unsigned i=0;i<8;++i){
   struct fxw_rect r=scene==0?(struct fxw_rect){20+(int)i*80,100,44,300}:
       scene==1?(struct fxw_rect){10+(int)i*60,100,20,20}:
       (struct fxw_rect){10+(int)i*70,470,84,42};
   assert(fxw_open(&manager,r,"clip",lower));
  }
  fxd_initialize(&fast);fxd_initialize(&reference);memset(pixels,0,sizeof pixels);
  reference_render(&reference,&manager,&sys);memcpy(expected,pixels,sizeof pixels);
  memset(pixels,0,sizeof pixels);fxd_render(&fast,&manager,&sys);
  assert(!memcmp(expected,pixels,sizeof pixels));
 }
 fills=glyphs=wide_glyphs=begins=ends=filled_pixels=0;
}
int main(void)
{
 static struct fxd_display d;static struct fx_system s;
 hidden_window_comparison();
 struct fxw_manager m;fx_handle terminal;fxw_handle a,b;
 struct fx_damage td;struct fxl_parts p;unsigned count,before;unsigned char outside;
 const struct fxw_rect extreme={INT_MIN,INT_MIN,INT_MAX,INT_MAX};
 fx_initialize(&s);assert(!fxw_initialize(&m,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT));terminal=fx_open(&s,60,24);assert(terminal);
 a=fxw_open(&m,(struct fxw_rect){14,96,484,408},"Pixel terminal",terminal);assert(a);
 assert(fxl_layout(fxw_view(&m,a)->rect,&p));
 assert(fx_write(&s,terminal,(const uint8_t *)"AB\x82\xa0",4)==0);
 {const char colored[]="\x1b[2;2H\x1b[44m \x1b[0m";
  assert(fx_write(&s,terminal,(const uint8_t *)colored,sizeof colored-1)==0);}
 fxd_initialize(&d);fxd_status(&d,"F2 new | F10 exit",(const unsigned char *)"",-1);
 window_damage(&d,&m);count=fxd_render(&d,&m,&s);assert(count&&wide_glyphs);
 /* An almost empty 1440-cell terminal must not issue 1440 glyph draws.
  * Its blank client pixels still need the correct cleared background. */
 assert(glyphs<160);
 assert(pixels[(p.client.y+10*16)*FXL_SCREEN_WIDTH+p.client.x+10*8]==0);
 assert(pixels[(p.client.y+16)*FXL_SCREEN_WIDTH+p.client.x+8]==4);
 assert(fxd_render(&d,&m,&s)==0);assert(begins==ends);
 /* Single-cell dirty repaint must not visit every terminal cell. */
 assert(fx_take_damage(&s,terminal,&td)>0);
 td=(struct fx_damage){1,0,1,1};fxd_terminal_damage(&d,&m,terminal,&td);
 outside=pixels[(p.client.y+40)*FXL_SCREEN_WIDTH+p.client.x+30];before=glyphs;
 {unsigned before_fills=fills,before_pixels=filled_pixels;
  assert(fxd_render(&d,&m,&s));assert(glyphs-before<=2);
  /* The one-cell top-client damage needs one black fill, never a desktop
   * fill followed by grey frame and black client fills. Cursor is outside. */
  assert(fills-before_fills==1&&filled_pixels-before_pixels==8U*16U);
 }
 assert(pixels[(p.client.y+40)*FXL_SCREEN_WIDTH+p.client.x+30]==outside);
 /* Damage on the trailing half still paints the complete SJIS glyph clipped. */
 td=(struct fx_damage){3,0,1,1};before=wide_glyphs;fxd_terminal_damage(&d,&m,terminal,&td);
 assert(fxd_render(&d,&m,&s));assert(wide_glyphs==before+1);
 /* Distant status and one cell must stay separate even in a dense client. */
 {unsigned char dense[600];memset(dense,'Q',sizeof dense);
  assert(fx_write(&s,terminal,dense,sizeof dense)==0);
  td=(struct fx_damage){0,0,60,20};fxd_terminal_damage(&d,&m,terminal,&td);
  assert(fxd_render(&d,&m,&s));
  before=glyphs;td=(struct fx_damage){1,0,1,1};
  fxd_terminal_damage(&d,&m,terminal,&td);
  fxd_status(&d,"separate status",(const unsigned char *)"",-1);
  assert(fxd_render(&d,&m,&s));assert(glyphs-before<=FXD_STATUS_CELLS+2U);
 }
 /* Top window occludes the lower client. Moving/closing repairs old pixels. */
 b=fxw_open(&m,(struct fxw_rect){18,118,80,80},"Top",0);assert(b);
 window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
 assert(pixels[118*FXL_SCREEN_WIDTH+18]==15);
 /* An opaque upper window suppresses lower output; exposing it must paint
  * the latest underlying state, not a stale saved framebuffer. */
 {const unsigned char update[]="\x1b[1;2HZ";
  assert(fx_write(&s,terminal,update,sizeof update-1)==0);
  td=(struct fx_damage){1,0,1,1};before=glyphs;
  fxd_terminal_damage(&d,&m,terminal,&td);
  assert(fxd_render(&d,&m,&s)==0&&glyphs==before);
 }
 /* Partially hidden damage is split around the upper frame, not repainted
  * through it. The upper title glyph must not be submitted again. */
 watched_x=24;watched_y=122;watched_code=0;
 td=(struct fx_damage){0,0,12,4};fxd_terminal_damage(&d,&m,terminal,&td);
 assert(fxd_render(&d,&m,&s));assert(!watched_code);
 watched_x=p.client.x+8;watched_y=p.client.y;watched_code=0;
 assert(!fxw_move(&m,b,24,140));window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
 assert(watched_code=='Z');
 assert(!fxw_close(&m,b));window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
 assert(!fxw_minimize(&m,a));window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
 assert(!fxw_restore(&m,a));window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
 /* Invalid/extreme damage cannot overflow or reach outside the framebuffer. */
 fxd_damage(&d,&extreme);assert(fxd_render(&d,&m,&s)==0);
 {const struct fxw_rect tiny={FXL_SCREEN_WIDTH-1,FXL_SCREEN_HEIGHT-1,INT_MAX,INT_MAX};fxd_damage(&d,&tiny);assert(fxd_render(&d,&m,&s));}
 before=glyphs;fxd_status(&d,"ready",(const unsigned char *)"\x82\xa0",1);
 assert(fxd_render(&d,&m,&s));assert(glyphs-before<=FXD_STATUS_CELLS);
 assert(fxd_render(&d,&m,&s)==0);assert(begins==ends&&fills&&glyphs);
 /* Bounded fragmentation fallback must preserve dirty coverage. */
 {unsigned i;for(i=0;i<FXD_DAMAGE_LIMIT+1;++i){
   struct fxw_rect r={(int)i*20,0,1,1};fxd_damage(&d,&r);
  }
  assert(d.damage_count==1&&d.damage[0].w==FXL_SCREEN_WIDTH&&d.damage[0].h==FXL_SCREEN_HEIGHT);
  assert(fxd_render(&d,&m,&s));
 }
 /* Seven separated covers exceed the subtraction fragment cap. Fall back
  * conservatively instead of losing a visible strip. */
 {fxw_handle cover[7];unsigned i;
  for(i=0;i<7;++i){cover[i]=fxw_open(&m,(struct fxw_rect){30+(int)i*50,140+(int)i*35,44,25},"cover",0);assert(cover[i]);}
  window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
  td=(struct fx_damage){0,0,60,24};fxd_terminal_damage(&d,&m,terminal,&td);
  assert(d.damage_count==1&&d.damage[0].x==p.client.x&&d.damage[0].y==p.client.y&&d.damage[0].w==p.client.w&&d.damage[0].h==p.client.h);
  assert(fxd_render(&d,&m,&s));
  for(i=0;i<7;++i)assert(!fxw_close(&m,cover[i]));
 }
 /* Marking a newly opened browser must preserve the already valid desktop. */
 fxd_initialize(&d);d.valid=1;
 fxd_browser_window(&d,&m,terminal);assert(d.valid);
 for(unsigned i=0;i<d.damage_count;++i)assert(d.damage[i].w<FXL_SCREEN_WIDTH);
 extreme_damage_comparison();cache_comparison(0);cache_comparison(1);move_comparison(0);move_comparison(1);screen_edge_comparison();
 puts("PASS pixel renderer dirty/occlusion/SJIS + cached scroll + copied window move/fallback full-image equivalence");return 0;
}
