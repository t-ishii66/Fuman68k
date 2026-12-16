/* Original independent fixtures for romaji, EUC and Shift-JIS boundaries. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../userland/canna/text.h"
static void spelling(const char *latin,const uint16_t *expected,size_t count)
{
    uint16_t text[FCAN_READING_MAX];
    assert(fcan_romaji(latin,text,FCAN_READING_MAX)==(int)count);
    assert(!memcmp(text,expected,count*sizeof text[0])&&text[count]==0);
}
int main(void)
{
    const uint16_t kanji[]={0xa4ab,0xa4f3,0xa4b8};
    const uint16_t gakkou[]={0xa4ac,0xa4c3,0xa4b3,0xa4a6};
    const uint16_t shinjuku[]={0xa4b7,0xa4f3,0xa4b8,0xa4e5,0xa4af};
    const uint16_t konnichiha[]={0xa4b3,0xa4f3,0xa4cb,0xa4c1,0xa4cf};
    const uint16_t nanya[]={0xa4f3,0xa4a2,0xa4cb,0xa4e3};
    spelling("kanji",kanji,3);spelling("KANJI",kanji,3);
    spelling("gakkou",gakkou,4);spelling("shinjuku",shinjuku,5);
    spelling("konnichiha",konnichiha,5);spelling("n'anya",nanya,4);
    {const uint16_t nna[]={0xa4f3,0xa4ca};spelling("nna",nna,2);}
    {const uint16_t nn[]={0xa4f3};spelling("nn",nn,1);}
    {const uint16_t kya[]={0xa4ad,0xa4e3,0xa4f3,0xa4c7,0xa4a3,0xa1bc};spelling("kyandhi-",kya,6);}
    /* Unsupported spellings, invalid bytes and size errors must be atomic. */
    uint16_t out[FCAN_READING_MAX],before[FCAN_READING_MAX];
    memset(out,0xa5,sizeof out);memcpy(before,out,sizeof out);
    assert(fcan_romaji("k",out,FCAN_READING_MAX)==-1);
    assert(fcan_romaji("qq",out,FCAN_READING_MAX)==-1);
    assert(fcan_romaji("\xff",out,FCAN_READING_MAX)==-1);
    assert(fcan_romaji("kanji",out,3)==-2);
    assert(!memcmp(out,before,sizeof out));
    char longtext[600];memset(longtext,'a',sizeof longtext);longtext[599]=0;
    assert(fcan_romaji(longtext,out,FCAN_READING_MAX)==-2&&!memcmp(out,before,sizeof out));
    /* Published encodings of 漢字, 日本, かな, halfwidth kana and ASCII. */
    const uint16_t euc[]={0xb4c1,0xbbfa,0xc6fc,0xcbdc,0xa4ab,0xa4ca,0x8eb6,'A'};
    const unsigned char sjis[]={0x8a,0xbf,0x8e,0x9a,0x93,0xfa,0x96,0x7b,0x82,0xa9,0x82,0xc8,0xb6,'A'};
    unsigned char bytes[64],saved[64];memset(bytes,0x5a,sizeof bytes);memcpy(saved,bytes,sizeof bytes);
    assert(fcan_sjis(euc,8,bytes,sizeof sjis)==-2&&!memcmp(bytes,saved,sizeof bytes));
    assert(fcan_sjis(euc,8,bytes,sizeof bytes)==sizeof sjis);
    assert(!memcmp(bytes,sjis,sizeof sjis)&&bytes[sizeof sjis]==0&&bytes[sizeof sjis+1]==0x5a);
    memcpy(saved,bytes,sizeof bytes);
    const uint16_t bad[]={0xb4c1,0x8fa1};
    assert(fcan_sjis(bad,2,bytes,sizeof bytes)==-1&&!memcmp(bytes,saved,sizeof bytes));
    assert(fcan_sjis(euc,0,bytes,0)==-2&&!memcmp(bytes,saved,sizeof bytes));
    puts("PASS Canna romaji, n/nn/gemination, capacity guards and Shift-JIS encoding");
    return 0;
}
