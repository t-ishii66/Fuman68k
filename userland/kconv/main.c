/* Original Fuman68k file encoding converter, MIT.
 * File bytes use DOS binary I/O; original input and existing outputs stay intact. */
#include <stdint.h>
#include <x68k/dos.h>
#include "codec.h"
static unsigned char input_block[2048],output_block[2048];
static unsigned input_pos,input_count,output_count,position,error_position;
static uint32_t error_character;
static int input_fd,output_fd;
static int equal(const char *a,const char *b)
{
    while(*a&&*b){unsigned x=(unsigned char)*a++,y=(unsigned char)*b++;
        if(x>='A'&&x<='Z')x+=32;
        if(y>='A'&&y<='Z')y+=32;
        if(x!=y)return 0;
    }return !*a&&!*b;
}
static void message(const char *s)
{unsigned n=0;while(s[n])++n;(void)_dos_write(2,s,(int)n);}
static void number(unsigned value)
{char text[11];unsigned n=0;do{text[n++]=(char)('0'+value%10);value/=10;}while(value);while(n) {char c=text[--n];(void)_dos_write(2,&c,1);}}
static void error(int status)
{
    if(status==3){message("KCONV: invalid or truncated input at byte ");number(error_position);}
    else if(status==4){
        char hex[7];static const char digits[]="0123456789ABCDEF";
        for(unsigned i=0;i<6;i++)hex[5-i]=digits[(error_character>>(i*4))&15];
        hex[6]=0;
        message("KCONV: character U+");message(hex);message(" is not representable at byte ");number(error_position);
    }else message("KCONV: file I/O failed");
    message("\r\n");
}
static int encoding(const char *name,enum kc_encoding *out)
{
    if(equal(name,"sjis")||equal(name,"shift-jis")||equal(name,"shift_jis"))*out=KC_SJIS;
    else if(equal(name,"euc")||equal(name,"euc-jp")||equal(name,"euc_jp"))*out=KC_EUC;
    else if(equal(name,"utf8")||equal(name,"utf-8"))*out=KC_UTF8;
    else return -1;
    return 0;
}
static void help(void)
{
    _dos_print("KCONV -f sjis|euc|utf8 -t sjis|euc|utf8 INPUT OUTPUT\r\n"
        "Convert Shift-JIS, EUC-JP and strict UTF-8 files. OUTPUT must be new.\r\n"
        "The input is validated before OUTPUT is created. No silent replacement.\r\n"
        "Line endings and half-width kana are preserved. UTF-8 BOM is removed.\r\n"
        "CP932/JIS X 0213 extensions are not supported.\r\n");
}
/* -2 I/O error, -1 EOF; bytes are never interpreted as text-mode EOF. */
static int next_byte(void)
{
    if(input_pos==input_count){
        int n=_dos_read(input_fd,(char *)input_block,sizeof input_block);
        if(n<0)return -2;
        if(!n)return -1;
        input_count=(unsigned)n;input_pos=0;
    }
    ++position;return input_block[input_pos++];
}
static int flush(void)
{
    unsigned done=0;
    while(done<output_count){
        int n=_dos_write(output_fd,(const char *)output_block+done,(int)(output_count-done));
        if(n<=0||(unsigned)n>output_count-done)return -1;
        done+=(unsigned)n;
    }
    output_count=0;return 0;
}
static int convert(enum kc_encoding from,enum kc_encoding to,int validate_only)
{
    unsigned char bytes[4],converted[4];unsigned have=0,first=1,start=0;
    input_pos=input_count=output_count=position=0;
    for(;;){
        int c=next_byte();
        if(c==-2)return 1;
        if(c==-1){if(have){error_position=start;return 3;}break;}
        if(!have)start=position-1;
        bytes[have++]=(unsigned char)c;
        uint32_t cp;unsigned used=0;
        int status=kc_decode(from,bytes,have,&used,&cp);
        if(status<0||(status==0&&have==sizeof bytes)){error_position=start;return 3;}
        if(!status)continue;
        if(used!=have)return 1;
        have=0;
        if(first&&from==KC_UTF8&&cp==0xfeff){first=0;continue;}
        first=0;
        int n=kc_encode(to,cp,converted);
        if(n<0){error_position=start;error_character=cp;return 4;}
        if(!validate_only){
            if(output_count+(unsigned)n>sizeof output_block&&flush()<0)return 1;
            for(int i=0;i<n;i++)output_block[output_count++]=converted[i];
        }
    }
    return !validate_only&&flush()<0?1:0;
}
int main(int argc,char **argv)
{
    enum kc_encoding from=KC_SJIS,to=KC_SJIS;int from_set=0,to_set=0;
    const char *input=0,*output=0;
    for(int i=1;i<argc;i++){
        if(equal(argv[i],"--help")||equal(argv[i],"-h")){help();return 0;}
        if(equal(argv[i],"-f")&&i+1<argc){if(from_set||encoding(argv[++i],&from)<0){help();return 2;}from_set=1;}
        else if(equal(argv[i],"-t")&&i+1<argc){if(to_set||encoding(argv[++i],&to)<0){help();return 2;}to_set=1;}
        else if(argv[i][0]=='-'){help();return 2;}
        else if(!input)input=argv[i];
        else if(!output)output=argv[i];
        else {help();return 2;}
    }
    if(!from_set||!to_set||!input||!output){help();return 2;}
    input_fd=_dos_open(input,0);
    if(input_fd<0){message("KCONV: cannot open input\r\n");return 1;}
    if(_dos_seek(input_fd,0,0)!=0){message("KCONV: input must be a seekable file\r\n");(void)_dos_close(input_fd);return 1;}
    kc_init();
    int status=convert(from,to,1);
    if(status){error(status);(void)_dos_close(input_fd);return status;}
    if(_dos_seek(input_fd,0,0)!=0){message("KCONV: cannot rewind input\r\n");(void)_dos_close(input_fd);return 1;}
    output_fd=_dos_newfile(output,0);
    if(output_fd<0){message("KCONV: cannot create output (it must not exist)\r\n");(void)_dos_close(input_fd);return 1;}
    status=convert(from,to,0);
    if(_dos_close(output_fd)<0&&!status)status=1;
    if(_dos_close(input_fd)<0&&!status)status=1;
    if(status){
        error(status);
        if(_dos_delete(output)<0)message("KCONV: cannot remove incomplete new output\r\n");
    }
    return status;
}
