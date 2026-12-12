#include "config_devices.h"
#include "human_name.h"
static unsigned upper(unsigned c){return c>='a'&&c<='z'?c-32:c;}
static int space(unsigned c){return c==' '||c=='\t';}
int config_devices_parse(const unsigned char *line,unsigned bytes,struct config_device_line *out)
{
    static const char key[]="DEVICE";
    unsigned i=0,j,start,end,n=0,first=0,quoted=0,in_word=0;
    if(!line||!out)return -13;
    /* A caller supplies one logical line, optionally with terminal CR/LF. */
    for(end=0;end<bytes && line[end] && line[end]!=26;++end){}
    while(end && (line[end-1]=='\r'||line[end-1]=='\n'))--end;
    while(i<end && space(line[i]))++i;
    if(i==end||line[i]==';'||line[i]=='#'||line[i]=='*')return 0;
    for(j=0;j<6;++j)if(i+j>=end||upper(line[i+j])!=(unsigned)key[j])return 0;
    i+=6;if(i<end && !space(line[i]) && line[i]!='=')return 0;
    while(i<end && space(line[i]))++i;
    if(i==end||line[i++]!='=')return -13;
    while(i<end && space(line[i]))++i;
    start=i;if(i==end)return -13;
    if(end-start>=CONFIG_DEVICE_LINE_BYTES)return -8;
    for(j=0;j<end-start;++j)out->raw[j]=(char)line[start+j];
    out->raw[end-start]=0;out->argc=out->args_bytes=0;out->path[0]=0;
    while(i<end) {
        unsigned c=line[i++];
        if(c=='\r'||c=='\n')return -13;
        if(c=='"') {quoted=!quoted;in_word=1;continue;}
        if(!quoted && space(c)) {
            if(in_word) {
                if(!n || out->args[n-1]==0)return -13; /* no empty token */
                if(n+2>CONFIG_DEVICE_LINE_BYTES)return -8;
                out->args[n++]=0;++out->argc;if(out->argc==1)first=n-1;
                in_word=0;
            }
            continue;
        }
        if(n+3>CONFIG_DEVICE_LINE_BYTES)return -8;
        out->args[n++]=(unsigned char)c;in_word=1;
        if(human_name_sjis_lead((unsigned char)c)) {
            if(i==end||line[i]<0x40||line[i]>0xfc||line[i]==0x7f)return -13;
            out->args[n++]=line[i++];
        }
    }
    if(quoted)return -13;
    if(in_word) {
        if(!n || out->args[n-1]==0)return -13;
        if(n+2>CONFIG_DEVICE_LINE_BYTES)return -8;
        out->args[n++]=0;++out->argc;if(out->argc==1)first=n-1;
    }
    if(!out->argc)return -13;
    if(first>=CONFIG_DEVICE_PATH_BYTES)return -8;
    for(i=0;i<first;++i)out->path[i]=(char)out->args[i];
    out->path[first]=0;
    out->args[n++]=0;out->args_bytes=n;return 1;
}
