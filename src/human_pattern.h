/* Independently authored from public FILES/NFILES wildcard observations.
 * Syntax is 18+3 bytes; standard comparison key remains first8+extension3. */
#ifndef FUMAN_HUMAN_PATTERN_H
#define FUMAN_HUMAN_PATTERN_H
#include "human_name.h"
static inline int human_pattern_compile(const char *input, unsigned char key[11])
{
    unsigned char value[HUMAN_NAME_BYTES];
    unsigned i=0,j,field=0,n=0,raw=0,wild=0;
    if(!input[0]) return -2;
    for(j=0;j<HUMAN_NAME_BYTES;++j) value[j]=' ';
    while(i<23) {
        unsigned char c=(unsigned char)input[i];
        unsigned limit=field?3:18, significant=field?3:8;
        if(!c) {human_name_key(value,key);return (int)wild;}
        if(c=='.' && !field) {field=18;n=raw=0;++i;continue;}
        if(c=='*') {
            if(raw+1>limit || i+1>=23 || (input[i+1] && input[i+1]!='.')) return -13;
            ++raw;if(n<significant) wild+=significant-n;
            while(n<limit) value[field+n++]='?';
            ++i;continue;
        }
        if(c=='?') {
            if(raw+1>limit || n>=limit) return -13;
            value[field+n++]='?';++raw;++wild;++i;continue;
        }
        if(human_name_lead(c)) {
            unsigned char tail;
            if(raw+2>limit || n+2>limit || i+1>=23) return -13;
            tail=(unsigned char)input[i+1];
            if(!human_name_tail(tail,1)) return -13;
            if(tail=='*' || tail=='?') {
                value[field+n++]=c;++raw;++i;continue;
            }
            value[field+n++]=c;value[field+n++]=tail;raw+=2;i+=2;
        } else {
            if(c==' ' && n) {
                unsigned end=i;
                while(end<23 && input[end]==' ') ++end;
                if(end==23 || input[end]) return -13;
                i=end;continue;
            }
            if(!human_name_single(c) || raw+1>limit || n>=limit) return -13;
            value[field+n++]=c;++raw;++i;
        }
    }
    return -13;
}
/* A question consumes one byte, including padding. Only a literal pattern
 * lead protects its following trail from ASCII folding; wildcard alignment
 * may deliberately split a stored two-byte character, as observed publicly. */
static inline int human_pattern_matches(const unsigned char entry[11], const unsigned char key[11])
{
    unsigned i,trail=0;
    for(i=0;i<11;++i) {
        unsigned char a=entry[i],b=key[i];
        if(i==8) trail=0;
        if(trail) {if(a!=b)return 0;trail=0;continue;}
        if(b=='?') continue;
        if(a>='a' && a<='z') a-=32;
        if(b>='a' && b<='z') b-=32;
        if(a!=b) return 0;
        trail=human_name_key_lead(key[i],i);
    }
    return 1;
}
/* Parent names may use the public search grammar. Final file leaves remain
 * strict; directory callers explicitly opt in only for a separated parent. */
static inline int human_parent_component(const char *path, unsigned char key[11],
    const char **next, unsigned final_parent)
{
    char part[23]; unsigned i; int n,kind=human_path_component(path,key,next);
    if (kind) return kind;
    n=human_name_component_bytes(path,23);
    if (n<1 || n>22 || (!human_path_separator((unsigned char)path[n]) && !final_parent)) return 0;
    for (i=0;i<(unsigned)n;++i) part[i]=path[i];
    part[n]=0;
    if (human_pattern_compile(part,key)<=0) return 0;
    *next=path+n;
    if (human_path_separator((unsigned char)path[n])) {++*next;return 2;}
    return 1;
}
#endif
