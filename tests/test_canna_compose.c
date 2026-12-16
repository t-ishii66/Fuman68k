/* Original Fuman68k pure preedit tests, MIT. */
#include <assert.h>
#include <string.h>
#include "../userland/canna/compose.h"
static void feed(struct fcan_compose *s,const char *p)
{for(;*p;p++)assert(fcan_compose_feed(s,(unsigned char)*p)==0);}
static void same_batch(const char *text)
{
    struct fcan_compose s;uint16_t expected[FCAN_READING_MAX];
    int n=fcan_romaji(text,expected,FCAN_READING_MAX);assert(n>=0);
    fcan_compose_init(&s);feed(&s,text);assert(fcan_compose_finish(&s)==0);
    assert(s.length==(size_t)n&&!s.pending[0]);assert(!memcmp(s.kana,expected,((size_t)n+1)*sizeof(*expected)));
}
int main(void)
{
    struct fcan_compose s,saved;uint16_t unit[2]={0x1234,0x5678};
    const char *examples[]={"nihongo","watashihanihonjindesu","kanji","konnichiha","n","nn","nna","nnna","n'ya","nya","kya","gakkou","kitte","maccha","ltsu","xtsu","NihonGO!","n,","123 -?"};
    for(size_t i=0;i<sizeof examples/sizeof(*examples);i++)same_batch(examples[i]);
    fcan_compose_init(&s);assert(fcan_compose_empty(&s));feed(&s,"ky");assert(!s.length&&!strcmp(s.pending,"ky"));saved=s;
    assert(fcan_compose_finish(&s)==-1&&!memcmp(&s,&saved,sizeof(s)));
    assert(fcan_compose_feed(&s,'q')==-1&&!memcmp(&s,&saved,sizeof(s)));
    feed(&s,"a");assert(s.length==2&&s.kana[0]==0xa4ad&&s.kana[1]==0xa4e3&&!s.pending[0]);
    assert(fcan_compose_feed(&s,8)==0&&s.length==1&&s.kana[0]==0xa4ad&&s.kana[1]==0);
    feed(&s,"k");assert(fcan_compose_feed(&s,127)==0&&s.length==1&&!s.pending[0]);
    assert(fcan_compose_feed(&s,27)==0&&fcan_compose_empty(&s));
    feed(&s,"n");assert(s.length==0&&!strcmp(s.pending,"n"));assert(fcan_compose_finish(&s)==0&&s.length==1&&s.kana[0]==0xa4f3);
    fcan_compose_clear(&s);for(unsigned i=0;i<FCAN_READING_MAX-1;i++)feed(&s,"a");
    saved=s;assert(fcan_compose_feed(&s,'a')==-2&&!memcmp(&s,&saved,sizeof(s)));
    feed(&s,"k");saved=s;assert(fcan_compose_feed(&s,'a')==-2&&!memcmp(&s,&saved,sizeof(s)));
    assert(fcan_compose_feed(&s,8)==0&&!s.pending[0]);assert(fcan_compose_feed(&s,8)==0&&s.length==FCAN_READING_MAX-2);feed(&s,"a");
    saved=s;assert(fcan_compose_feed(&s,0x80)==-1&&!memcmp(&s,&saved,sizeof(s)));assert(fcan_compose_feed(&s,0x100)==-1&&!memcmp(&s,&saved,sizeof(s)));
    assert(fcan_romaji_unit("ky",0,unit)==0&&unit[0]==0x1234&&unit[1]==0x5678);
    assert(fcan_romaji_unit("q",0,unit)==-1&&unit[0]==0x1234&&unit[1]==0x5678);
    assert(fcan_romaji_unit("nn",1,unit)==2&&unit[0]==0xa4f3&&unit[1]==0);
    return 0;
}
