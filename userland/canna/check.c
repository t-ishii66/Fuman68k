/* Original Fuman68k local Canna diagnostic, MIT. */
#include <stdio.h>
#include "service.h"
#define CANNA_NEW_WCHAR_AWARE
#define CANNA_WCHAR16
#include <canna/RK.h>
int main(int argc,char **argv)
{
    int context, count, found=0;
    RkStat stats;
    unsigned short reading[]={0xa4abu,0xa4f3u,0xa4b8u,0};
    unsigned short result[256];
    if(argc>2){puts("Usage: CANCHK [dictionary-home]");return 2;}
    context=RkwInitialize(argc==2?argv[1]:fcan_dictionary_home());
    if(context<0){puts("CANNA FAIL initialize");return 1;}
    if(RkwSetDicPath(context,"canna")<0){puts("CANNA FAIL dictionary path");RkwFinalize();return 1;}
    if(RkwMountDic(context,"iroha",0)<0){puts("CANNA FAIL mount iroha");RkwFinalize();return 1;}
    count=RkwBgnBun(context,reading,3,RK_XFER);
    if(count<=0){puts("CANNA FAIL conversion");RkwFinalize();return 1;}
    if(RkwGetStat(context,&stats)<0||stats.maxcand<1||stats.maxcand>4096){
        puts("CANNA FAIL candidate count");RkwFinalize();return 1;
    }
    for(int n=0;n<stats.maxcand;n++){
        count=RkwGetKanji(context,result,256);
        if(count==2&&result[0]==0xb4c1&&result[1]==0xbbfa){found=1;break;}
        if(RkwNext(context)<0)break;
    }
    if(!found){puts("CANNA FAIL expected kanji");RkwEndBun(context,0);RkwFinalize();return 1;}
    puts("CANNA candidate: B4C1 BBFA");
    RkwEndBun(context,0);RkwFinalize();
    puts("CANNA PASS local conversion");return 0;
}
