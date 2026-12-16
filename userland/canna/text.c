/* Original Fuman68k romaji and EUC-to-Shift-JIS conversion, MIT.
 * Tables describe kana spellings; no upstream input-method code is included. */
#include "text.h"
#include <string.h>
struct spelling {const char *latin;uint16_t kana[2];};
static const struct spelling spellings[]={
    {"dhi",{0xa4c7,0xa4a3}},
    {"thi",{0xa4c6,0xa4a3}},
    {"dhu",{0xa4c7,0xa4e5}},
    {"thu",{0xa4c6,0xa4e5}},
    {"ltsu",{0xa4c3,0x0000}},
    {"xtsu",{0xa4c3,0x0000}},
    {"bya",{0xa4d3,0xa4e3}},
    {"byo",{0xa4d3,0xa4e7}},
    {"byu",{0xa4d3,0xa4e5}},
    {"cha",{0xa4c1,0xa4e3}},
    {"che",{0xa4c1,0xa4a7}},
    {"chi",{0xa4c1,0x0000}},
    {"cho",{0xa4c1,0xa4e7}},
    {"chu",{0xa4c1,0xa4e5}},
    {"cya",{0xa4c1,0xa4e3}},
    {"cyo",{0xa4c1,0xa4e7}},
    {"cyu",{0xa4c1,0xa4e5}},
    {"dya",{0xa4c2,0xa4e3}},
    {"dyo",{0xa4c2,0xa4e7}},
    {"dyu",{0xa4c2,0xa4e5}},
    {"gya",{0xa4ae,0xa4e3}},
    {"gyo",{0xa4ae,0xa4e7}},
    {"gyu",{0xa4ae,0xa4e5}},
    {"hya",{0xa4d2,0xa4e3}},
    {"hyo",{0xa4d2,0xa4e7}},
    {"hyu",{0xa4d2,0xa4e5}},
    {"jya",{0xa4b8,0xa4e3}},
    {"jyo",{0xa4b8,0xa4e7}},
    {"jyu",{0xa4b8,0xa4e5}},
    {"kya",{0xa4ad,0xa4e3}},
    {"kyo",{0xa4ad,0xa4e7}},
    {"kyu",{0xa4ad,0xa4e5}},
    {"ltu",{0xa4c3,0x0000}},
    {"lya",{0xa4e3,0x0000}},
    {"lyo",{0xa4e7,0x0000}},
    {"lyu",{0xa4e5,0x0000}},
    {"mya",{0xa4df,0xa4e3}},
    {"myo",{0xa4df,0xa4e7}},
    {"myu",{0xa4df,0xa4e5}},
    {"nya",{0xa4cb,0xa4e3}},
    {"nyo",{0xa4cb,0xa4e7}},
    {"nyu",{0xa4cb,0xa4e5}},
    {"pya",{0xa4d4,0xa4e3}},
    {"pyo",{0xa4d4,0xa4e7}},
    {"pyu",{0xa4d4,0xa4e5}},
    {"rya",{0xa4ea,0xa4e3}},
    {"ryo",{0xa4ea,0xa4e7}},
    {"ryu",{0xa4ea,0xa4e5}},
    {"sha",{0xa4b7,0xa4e3}},
    {"she",{0xa4b7,0xa4a7}},
    {"shi",{0xa4b7,0x0000}},
    {"sho",{0xa4b7,0xa4e7}},
    {"shu",{0xa4b7,0xa4e5}},
    {"sya",{0xa4b7,0xa4e3}},
    {"syo",{0xa4b7,0xa4e7}},
    {"syu",{0xa4b7,0xa4e5}},
    {"tsu",{0xa4c4,0x0000}},
    {"tya",{0xa4c1,0xa4e3}},
    {"tyo",{0xa4c1,0xa4e7}},
    {"tyu",{0xa4c1,0xa4e5}},
    {"xtu",{0xa4c3,0x0000}},
    {"xya",{0xa4e3,0x0000}},
    {"xyo",{0xa4e7,0x0000}},
    {"xyu",{0xa4e5,0x0000}},
    {"zya",{0xa4b8,0xa4e3}},
    {"zyo",{0xa4b8,0xa4e7}},
    {"zyu",{0xa4b8,0xa4e5}},
    {"ba",{0xa4d0,0x0000}},
    {"be",{0xa4d9,0x0000}},
    {"bi",{0xa4d3,0x0000}},
    {"bo",{0xa4dc,0x0000}},
    {"bu",{0xa4d6,0x0000}},
    {"da",{0xa4c0,0x0000}},
    {"de",{0xa4c7,0x0000}},
    {"di",{0xa4c2,0x0000}},
    {"do",{0xa4c9,0x0000}},
    {"du",{0xa4c5,0x0000}},
    {"fa",{0xa4d5,0xa4a1}},
    {"fe",{0xa4d5,0xa4a7}},
    {"fi",{0xa4d5,0xa4a3}},
    {"fo",{0xa4d5,0xa4a9}},
    {"fu",{0xa4d5,0x0000}},
    {"ga",{0xa4ac,0x0000}},
    {"ge",{0xa4b2,0x0000}},
    {"gi",{0xa4ae,0x0000}},
    {"go",{0xa4b4,0x0000}},
    {"gu",{0xa4b0,0x0000}},
    {"ha",{0xa4cf,0x0000}},
    {"he",{0xa4d8,0x0000}},
    {"hi",{0xa4d2,0x0000}},
    {"ho",{0xa4db,0x0000}},
    {"hu",{0xa4d5,0x0000}},
    {"ja",{0xa4b8,0xa4e3}},
    {"je",{0xa4b8,0xa4a7}},
    {"ji",{0xa4b8,0x0000}},
    {"jo",{0xa4b8,0xa4e7}},
    {"ju",{0xa4b8,0xa4e5}},
    {"ka",{0xa4ab,0x0000}},
    {"ke",{0xa4b1,0x0000}},
    {"ki",{0xa4ad,0x0000}},
    {"ko",{0xa4b3,0x0000}},
    {"ku",{0xa4af,0x0000}},
    {"la",{0xa4a1,0x0000}},
    {"le",{0xa4a7,0x0000}},
    {"li",{0xa4a3,0x0000}},
    {"lo",{0xa4a9,0x0000}},
    {"lu",{0xa4a5,0x0000}},
    {"ma",{0xa4de,0x0000}},
    {"me",{0xa4e1,0x0000}},
    {"mi",{0xa4df,0x0000}},
    {"mo",{0xa4e2,0x0000}},
    {"mu",{0xa4e0,0x0000}},
    {"na",{0xa4ca,0x0000}},
    {"ne",{0xa4cd,0x0000}},
    {"ni",{0xa4cb,0x0000}},
    {"no",{0xa4ce,0x0000}},
    {"nu",{0xa4cc,0x0000}},
    {"pa",{0xa4d1,0x0000}},
    {"pe",{0xa4da,0x0000}},
    {"pi",{0xa4d4,0x0000}},
    {"po",{0xa4dd,0x0000}},
    {"pu",{0xa4d7,0x0000}},
    {"ra",{0xa4e9,0x0000}},
    {"re",{0xa4ec,0x0000}},
    {"ri",{0xa4ea,0x0000}},
    {"ro",{0xa4ed,0x0000}},
    {"ru",{0xa4eb,0x0000}},
    {"sa",{0xa4b5,0x0000}},
    {"se",{0xa4bb,0x0000}},
    {"si",{0xa4b7,0x0000}},
    {"so",{0xa4bd,0x0000}},
    {"su",{0xa4b9,0x0000}},
    {"ta",{0xa4bf,0x0000}},
    {"te",{0xa4c6,0x0000}},
    {"ti",{0xa4c1,0x0000}},
    {"to",{0xa4c8,0x0000}},
    {"tu",{0xa4c4,0x0000}},
    {"wa",{0xa4ef,0x0000}},
    {"we",{0xa4a6,0xa4a7}},
    {"wi",{0xa4a6,0xa4a3}},
    {"wo",{0xa4f2,0x0000}},
    {"xa",{0xa4a1,0x0000}},
    {"xe",{0xa4a7,0x0000}},
    {"xi",{0xa4a3,0x0000}},
    {"xo",{0xa4a9,0x0000}},
    {"xu",{0xa4a5,0x0000}},
    {"ya",{0xa4e4,0x0000}},
    {"yo",{0xa4e8,0x0000}},
    {"yu",{0xa4e6,0x0000}},
    {"za",{0xa4b6,0x0000}},
    {"ze",{0xa4bc,0x0000}},
    {"zi",{0xa4b8,0x0000}},
    {"zo",{0xa4be,0x0000}},
    {"zu",{0xa4ba,0x0000}},
    {"a",{0xa4a2,0x0000}},
    {"e",{0xa4a8,0x0000}},
    {"i",{0xa4a4,0x0000}},
    {"o",{0xa4aa,0x0000}},
    {"u",{0xa4a6,0x0000}},
};
static unsigned lower(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
static int vowel(unsigned c){return c=='a'||c=='i'||c=='u'||c=='e'||c=='o';}
int fcan_romaji_unit(const char *input,int final,uint16_t kana[2])
{
    unsigned c,next;uint16_t first=0,second=0;int consumed=1,prefix=0;
    if(!input||!kana||!input[0])return -1;
    c=lower((unsigned char)input[0]);next=lower((unsigned char)input[1]);
    if(c>=128||c<32||c==127)return -1;
    if(c=='n'&&(!next||next=='n'||next=='\''||(!vowel(next)&&next!='y'))){
        if(!next&&!final)return 0;
        if(next=='n'&&!input[2]&&!final)return 0;
        first=0xa4f3;
        if(next=='\''||(next=='n'&&!input[2]))consumed=2;
    }else if(c==next&&c>='a'&&c<='z'&&!vowel(c)&&c!='n'){
        int valid=0;
        for(size_t i=0;i<sizeof spellings/sizeof spellings[0];++i){
            size_t k=0;
            while(input[1+k]&&spellings[i].latin[k]&&
                  (unsigned char)spellings[i].latin[k]==lower((unsigned char)input[1+k]))++k;
            if(!spellings[i].latin[k]||(!final&&!input[1+k])){valid=1;break;}
        }
        if(!valid)return -1;
        first=0xa4c3;
    }else if(c>='a'&&c<='z'){
        for(size_t i=0;i<sizeof spellings/sizeof spellings[0];++i){
            size_t k=0;
            while(spellings[i].latin[k]&&input[k]&&
                  (unsigned char)spellings[i].latin[k]==lower((unsigned char)input[k]))++k;
            if(!spellings[i].latin[k]){first=spellings[i].kana[0];second=spellings[i].kana[1];consumed=(int)k;break;}
            if(!input[k])prefix=1;
        }
        if(!first)return prefix&&!final?0:-1;
    }else{
        switch(c){
        case '-':first=0xa1bc;break;case '.':first=0xa1a3;break;
        case ',':first=0xa1a2;break;case '!':first=0xa1aa;break;
        case '?':first=0xa1a9;break;default:first=(uint16_t)c;
        }
    }
    kana[0]=first;kana[1]=second;return consumed;
}
int fcan_romaji(const char *input,uint16_t *out,size_t capacity)
{
    uint16_t buffer[FCAN_READING_MAX];size_t pos=0,len=0;
    if(!input||!out)return -1;
    while(input[pos]){
        unsigned c=lower((unsigned char)input[pos]);
        unsigned next=lower((unsigned char)input[pos+1]);
        uint16_t first=0,second=0;size_t consumed=1;
        if(c>=128)return -1;
        if(c=='n'&&(next=='\''||next=='n'||!next||(!vowel(next)&&next!='y'))){
            first=0xa4f3;
            if(next=='\''||(next=='n'&&!input[pos+2]))consumed=2;
        }else if(c==next&&c>='a'&&c<='z'&&!vowel(c)&&c!='n'){
            /* A doubled consonant is valid only if the following syllable exists. */
            int valid=0;
            for(size_t i=0;i<sizeof spellings/sizeof spellings[0];++i){
                size_t k=0;
                while(spellings[i].latin[k]&&input[pos+1+k]&&
                      (unsigned char)spellings[i].latin[k]==lower((unsigned char)input[pos+1+k]))++k;
                if(!spellings[i].latin[k]){valid=1;break;}
            }
            if(!valid)return -1;
            first=0xa4c3;
        }else if(c>='a'&&c<='z'){
            for(size_t i=0;i<sizeof spellings/sizeof spellings[0];++i){
                size_t k=0;
                while(spellings[i].latin[k]&&input[pos+k]&&
                      (unsigned char)spellings[i].latin[k]==lower((unsigned char)input[pos+k]))++k;
                if(!spellings[i].latin[k]){
                    first=spellings[i].kana[0];second=spellings[i].kana[1];consumed=k;break;
                }
            }
            if(!first)return -1;
        }else{
            switch(c){
            case '-':first=0xa1bc;break;
            case '.':first=0xa1a3;break;
            case ',':first=0xa1a2;break;
            case '!':first=0xa1aa;break;
            case '?':first=0xa1a9;break;
            default:if(c<32||c==127)return -1;first=(uint16_t)c;
            }
        }
        if(len+(second?2:1)>=FCAN_READING_MAX)return -2;
        buffer[len++]=first;if(second)buffer[len++]=second;
        pos+=consumed;
    }
    if(len+1>capacity)return -2;
    memcpy(out,buffer,len*sizeof buffer[0]);out[len]=0;return (int)len;
}
int fcan_sjis(const uint16_t *input,size_t count,unsigned char *out,size_t capacity)
{
    size_t needed=0,pos=0;
    if(!input||!out)return -1;
    if(!capacity||count>SIZE_MAX/2)return -2;
    /* Validate first, so an invalid code unit or short buffer writes nothing. */
    for(size_t i=0;i<count;++i){
        unsigned hi=input[i]>>8,lo=input[i]&255;
        if(input[i]<128||(hi==0x8e&&lo>=0xa1&&lo<=0xdf))++needed;
        else if(hi>=0xa1&&hi<=0xfe&&lo>=0xa1&&lo<=0xfe)needed+=2;
        else return -1;
        if(needed>=capacity)return -2;
    }
    for(size_t i=0;i<count;++i){
        unsigned hi=input[i]>>8,lo=input[i]&255;
        if(input[i]<128)out[pos++]=(unsigned char)lo;
        else if(hi==0x8e)out[pos++]=(unsigned char)lo;
        else{
            unsigned row=hi&127,col=lo&127,lead=((row-0x21)>>1)+0x81,trail;
            if(lead>0x9f)lead+=0x40;
            if(row&1){trail=col+0x1f;if(trail>=0x7f)++trail;}
            else trail=col+0x7e;
            out[pos++]=(unsigned char)lead;out[pos++]=(unsigned char)trail;
        }
    }
    out[pos]=0;return (int)pos;
}
