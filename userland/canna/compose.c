/* Original Fuman68k streaming kana preedit model, MIT. */
#include "compose.h"
#include <string.h>
void fcan_compose_init(struct fcan_compose *s){memset(s,0,sizeof(*s));}
void fcan_compose_clear(struct fcan_compose *s){fcan_compose_init(s);}
int fcan_compose_empty(const struct fcan_compose *s){return !s->length&&!s->pending[0];}
static int drain(struct fcan_compose *s,int final)
{
    while(s->pending[0]){
        uint16_t part[2];int consumed=fcan_romaji_unit(s->pending,final,part);
        size_t n;
        if(consumed<0)return -1;
        if(!consumed)return final?-1:0;
        n=part[1]?2:1;
        if(s->length+n>=FCAN_READING_MAX)return -2;
        s->kana[s->length++]=part[0];
        if(part[1])s->kana[s->length++]=part[1];
        s->kana[s->length]=0;
        memmove(s->pending,s->pending+consumed,strlen(s->pending+consumed)+1);
    }
    return 0;
}
int fcan_compose_feed(struct fcan_compose *s,unsigned key)
{
    struct fcan_compose next;size_t n;int r;
    if(!s)return -1;
    if(key==27){fcan_compose_clear(s);return 0;}
    if(key==8||key==127){
        n=strlen(s->pending);
        if(n)s->pending[n-1]=0;
        else if(s->length)s->kana[--s->length]=0;
        return 0;
    }
    if(key<32||key>=127)return -1;
    next=*s;n=strlen(next.pending);
    if(n+1>=sizeof(next.pending))return -2;
    next.pending[n]=(char)key;next.pending[n+1]=0;
    r=drain(&next,0);if(r)return r;
    *s=next;return 0;
}
int fcan_compose_finish(struct fcan_compose *s)
{
    struct fcan_compose next;int r;
    if(!s)return -1;
    next=*s;r=drain(&next,1);if(r)return r;
    *s=next;return 0;
}
