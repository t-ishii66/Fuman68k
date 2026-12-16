/* Original Fuman68k strict codec tests, MIT. */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "../userland/kconv/codec.h"
#include "../userland/kconv/tables.h"
static void error_unchanged(enum kc_encoding enc,const unsigned char *p,unsigned n,int expected)
{
    unsigned used=123;uint32_t cp=0xabcdef;
    assert(kc_decode(enc,p,n,&used,&cp)==expected);
    assert(used==123&&cp==0xabcdef);
}
static void unrepresentable(enum kc_encoding enc,uint32_t cp)
{
    unsigned char bytes[4]={1,2,3,4},copy[4];memcpy(copy,bytes,4);
    assert(kc_encode(enc,cp,bytes)==-1&&!memcmp(bytes,copy,4));
}
int main(void)
{
    kc_init();kc_init();
    /* Every Unicode scalar, including NUL, CR/LF, BOM and noncharacters. */
    for(uint32_t cp=0;cp<=0x10ffff;cp++){
        unsigned char bytes[6]={0xa5,0xa5,0xa5,0xa5,0xa5,0xa5};
        if(cp>=0xd800&&cp<=0xdfff){unrepresentable(KC_UTF8,cp);continue;}
        int n=kc_encode(KC_UTF8,cp,bytes);assert(n>=1&&n<=4);
        assert(bytes[n]==0xa5&&bytes[5]==0xa5);
        for(int i=0;i<n;i++)error_unchanged(KC_UTF8,bytes,(unsigned)i,0);
        unsigned used=0;uint32_t decoded=0;assert(kc_decode(KC_UTF8,bytes,6,&used,&decoded)==1&&used==(unsigned)n&&decoded==cp);
    }
    const unsigned char bad[][4]={{0x80},{0xc0,0xaf},{0xc1,0x80},{0xf5,0x80,0x80,0x80},
        {0xe0,0x80},{0xed,0xa0},{0xf0,0x80},{0xf4,0x90},{0xe2,0x28},{0xf0,0x90,0x80,0x7f},
        {0xfe},{0xff}};
    const unsigned sizes[]={1,2,2,4,2,2,2,2,2,4,1,1};
    for(unsigned i=0;i<sizeof sizes/sizeof(*sizes);i++)error_unchanged(KC_UTF8,bad[i],sizes[i],-1);
    for(int enc=KC_SJIS;enc<=KC_EUC;enc++){
        for(unsigned cp=0;cp<128;cp++){
            unsigned char b[4];unsigned used;uint32_t out;
            assert(kc_encode((enum kc_encoding)enc,cp,b)==1&&b[0]==cp);
            assert(kc_decode((enum kc_encoding)enc,b,1,&used,&out)==1&&used==1&&out==cp);
        }
        for(uint32_t cp=0xff61;cp<=0xff9f;cp++){
            unsigned char b[4];unsigned used;uint32_t out;int n=kc_encode((enum kc_encoding)enc,cp,b);
            assert(n==(enc==KC_SJIS?1:2));assert(kc_decode((enum kc_encoding)enc,b,n,&used,&out)==1&&out==cp&&used==(unsigned)n);
        }
        unrepresentable((enum kc_encoding)enc,0x00a5);unrepresentable((enum kc_encoding)enc,0x203e);
        unrepresentable((enum kc_encoding)enc,0x1f600);unrepresentable((enum kc_encoding)enc,0x110000);
        unrepresentable((enum kc_encoding)enc,0xd800);
    }
    const unsigned char japanese_sjis[]={0x93,0xfa,0x96,0x7b,0x8c,0xea};
    const unsigned char japanese_euc[]={0xc6,0xfc,0xcb,0xdc,0xb8,0xec};
    const uint32_t japanese[]={0x65e5,0x672c,0x8a9e};
    for(unsigned i=0;i<3;i++){
        unsigned used;uint32_t cp;unsigned char b[4];
        assert(kc_decode(KC_SJIS,japanese_sjis+2*i,2,&used,&cp)==1&&cp==japanese[i]&&used==2);
        assert(kc_encode(KC_EUC,cp,b)==2&&!memcmp(b,japanese_euc+2*i,2));
    }
    error_unchanged(KC_SJIS,(const unsigned char *)"\x81",1,0);
    error_unchanged(KC_SJIS,(const unsigned char *)"\x81\x7f",2,-1);
    error_unchanged(KC_SJIS,(const unsigned char *)"\x87\x40",2,-1); /* NEC extension */
    error_unchanged(KC_SJIS,(const unsigned char *)"\xed\x40",2,-1); /* IBM extension */
    error_unchanged(KC_SJIS,(const unsigned char *)"\xfa\x40",2,-1);
    error_unchanged(KC_EUC,(const unsigned char *)"\x8e",1,0);
    error_unchanged(KC_EUC,(const unsigned char *)"\x8e\xa0",2,-1);
    error_unchanged(KC_EUC,(const unsigned char *)"\x8f\xa1",2,0);
    error_unchanged(KC_EUC,(const unsigned char *)"\x8f\x80",2,-1);
    error_unchanged(KC_EUC,(const unsigned char *)"\xa1\x7f",2,-1);
    unsigned assigned[2]={0,0},only0212=0;
    for(unsigned plane=0;plane<2;plane++)for(unsigned row=0x21;row<=0x7e;row++)for(unsigned col=0x21;col<=0x7e;col++){
        unsigned char in[3],out[4];unsigned n=0,used;uint32_t cp,want=kc_jis_unicode(plane,row,col);
        if(plane)in[n++]=0x8f;
        in[n++]=(unsigned char)(row+0x80);in[n++]=(unsigned char)(col+0x80);
        if(!want){error_unchanged(KC_EUC,in,n,-1);continue;}
        assigned[plane]++;assert(kc_decode(KC_EUC,in,n,&used,&cp)==1&&cp==want&&used==n);
        int encoded=kc_encode(KC_EUC,cp,out);assert(encoded>0);
        assert(kc_decode(KC_EUC,out,(unsigned)encoded,&used,&cp)==1&&cp==want);
        encoded=kc_encode(KC_SJIS,want,out);
        if(!plane)assert(encoded==2&&kc_decode(KC_SJIS,out,2,&used,&cp)==1&&cp==want);
        else if(encoded<0)only0212++;
    }
    assert(assigned[0]==6879&&assigned[1]==6067&&only0212>0);
    unsigned char b[4];assert(kc_encode(KC_SJIS,0xff3c,b)==2&&b[0]==0x81&&b[1]==0x5f);
    assert(kc_encode(KC_EUC,0x7e,b)==1&&b[0]==0x7e);
    unrepresentable(KC_SJIS,0x2460);unrepresentable(KC_SJIS,0xff5e);
    return 0;
}
