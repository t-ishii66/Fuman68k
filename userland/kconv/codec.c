/* Original Fuman68k strict streaming character codecs, MIT. */
#include "codec.h"
#include "tables.h"
static uint16_t reverse[65536];
static int initialized;
void kc_init(void)
{
    if(initialized)return;
    for(unsigned plane=0;plane<2;plane++)
        for(unsigned row=0x21;row<=0x7e;row++)
            for(unsigned col=0x21;col<=0x7e;col++){
                uint32_t cp=kc_jis_unicode(plane,row,col);
                if(cp && cp<65536 && !(cp>=0xd800&&cp<=0xdfff) && !reverse[cp])
                    reverse[cp]=(uint16_t)((plane?0x8000:0)|((row-0x21)*94+col-0x21+1));
            }
    initialized=1;
}
static int mapped(unsigned plane,unsigned row,unsigned col,unsigned consumed,
                  unsigned *used,uint32_t *out)
{
    uint32_t cp=kc_jis_unicode(plane,row,col);
    if(!cp||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return -1;
    *used=consumed;*out=cp;return 1;
}
int kc_decode(enum kc_encoding encoding,const unsigned char *in,unsigned available,
              unsigned *used,uint32_t *out)
{
    unsigned a,b,n;uint32_t cp;
    if(!used||!out||(available&&!in)||encoding<KC_SJIS||encoding>KC_UTF8)return -1;
    if(!available)return 0;
    a=in[0];
    if(a<0x80){*used=1;*out=a;return 1;}
    if(encoding==KC_UTF8){
        if(a>=0xc2&&a<=0xdf){n=2;cp=a&31;}
        else if(a>=0xe0&&a<=0xef){n=3;cp=a&15;}
        else if(a>=0xf0&&a<=0xf4){n=4;cp=a&7;}
        else return -1;
        for(unsigned i=1;i<n;i++){
            if(i>=available)return 0;
            b=in[i];if(b<0x80||b>0xbf)return -1;
            if(i==1&&((a==0xe0&&b<0xa0)||(a==0xed&&b>=0xa0)||
                      (a==0xf0&&b<0x90)||(a==0xf4&&b>=0x90)))return -1;
            cp=(cp<<6)|(b&63);
        }
        *used=n;*out=cp;return 1;
    }
    if(encoding==KC_SJIS){
        unsigned row,col;
        if(a>=0xa1&&a<=0xdf){*used=1;*out=0xff61+a-0xa1;return 1;}
        if(!((a>=0x81&&a<=0x9f)||(a>=0xe0&&a<=0xef)))return -1;
        if(available<2)return 0;
        b=in[1];if(b<0x40||b>0xfc||b==0x7f)return -1;
        row=(a<0xa0?a-0x81:a-0xc1)*2+0x21;
        if(b>=0x9f){row++;col=b-0x7e;}
        else col=b-(b>0x7e?0x20:0x1f);
        if(row>0x7e||col<0x21||col>0x7e)return -1;
        return mapped(0,row,col,2,used,out);
    }
    if(a==0x8e){
        if(available<2)return 0;
        b=in[1];if(b<0xa1||b>0xdf)return -1;
        *used=2;*out=0xff61+b-0xa1;return 1;
    }
    if(a==0x8f){
        if(available<2)return 0;
        if(in[1]<0xa1||in[1]>0xfe)return -1;
        if(available<3)return 0;
        if(in[2]<0xa1||in[2]>0xfe)return -1;
        return mapped(1,in[1]-0x80,in[2]-0x80,3,used,out);
    }
    if(a<0xa1||a>0xfe)return -1;
    if(available<2)return 0;
    b=in[1];if(b<0xa1||b>0xfe)return -1;
    return mapped(0,a-0x80,b-0x80,2,used,out);
}
int kc_encode(enum kc_encoding encoding,uint32_t cp,unsigned char out[4])
{
    unsigned char buf[4];unsigned n;
    if(!out||encoding<KC_SJIS||encoding>KC_UTF8||cp>0x10ffff||
       (cp>=0xd800&&cp<=0xdfff))return -1;
    if(cp<0x80){buf[0]=(unsigned char)cp;n=1;}
    else if(encoding==KC_UTF8){
        if(cp<0x800){buf[0]=0xc0|(cp>>6);buf[1]=0x80|(cp&63);n=2;}
        else if(cp<0x10000){buf[0]=0xe0|(cp>>12);buf[1]=0x80|((cp>>6)&63);buf[2]=0x80|(cp&63);n=3;}
        else {buf[0]=0xf0|(cp>>18);buf[1]=0x80|((cp>>12)&63);buf[2]=0x80|((cp>>6)&63);buf[3]=0x80|(cp&63);n=4;}
    }else if(cp>=0xff61&&cp<=0xff9f){
        if(encoding==KC_SJIS){buf[0]=(unsigned char)(cp-0xff61+0xa1);n=1;}
        else {buf[0]=0x8e;buf[1]=(unsigned char)(cp-0xff61+0xa1);n=2;}
    }else{
        unsigned code,index,row,col,plane;
        if(cp>=65536)return -1;
        kc_init();code=reverse[cp];if(!code)return -1;
        plane=code>>15;index=(code&0x7fff)-1;row=index/94+0x21;col=index%94+0x21;
        if(encoding==KC_EUC){
            n=0;if(plane)buf[n++]=0x8f;
            buf[n++]=(unsigned char)(row+0x80);buf[n++]=(unsigned char)(col+0x80);
        }else{
            unsigned lead,trail;if(plane)return -1;
            lead=((row-0x21)>>1)+0x81;if(lead>0x9f)lead+=0x40;
            if(row&1){trail=col+0x1f;if(trail>=0x7f)trail++;}
            else trail=col+0x7e;
            buf[0]=(unsigned char)lead;buf[1]=(unsigned char)trail;n=2;
        }
    }
    for(unsigned i=0;i<n;i++)out[i]=buf[i];
    return (int)n;
}
