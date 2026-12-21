#include <assert.h>
#include <string.h>
#include "parse.h"

static void expect(const char *line,enum fsh_kind kind,const char *text,unsigned drive)
{
    struct {unsigned before;struct fsh_request request;unsigned after;} guarded;
    memset(&guarded,0xa5,sizeof guarded);
    guarded.before=0x12345678U;guarded.after=0xdeadbeefU;
    assert(fsh_parse(line,&guarded.request)==kind);
    assert(guarded.request.kind==kind);
    assert(guarded.before==0x12345678U && guarded.after==0xdeadbeefU);
    assert(!strcmp(guarded.request.text,text));
    assert(guarded.request.drive==drive);
}
int main(void)
{
    char line[FSH_LINE_BYTES+2],namevalue[256],*name,*value;
    unsigned i;
    expect("",FSH_EMPTY,"",0);
    expect(" \t ",FSH_EMPTY,"",0);
    expect(" CAPP.X one  TwO \t",FSH_EXTERNAL,"CAPP.X one  TwO \t",0);
    expect("B:\\BIN\\CAPP.X One Two",FSH_EXTERNAL,"B:\\BIN\\CAPP.X One Two",0);
    expect("CAPP.X/One",FSH_EXTERNAL,"CAPP.X/One",0);
    expect("APP.X \"Two Words\" | x",FSH_EXTERNAL,"APP.X \"Two Words\" | x",0);
    expect("HELP",FSH_HELP,"",0);
    expect("CD A:\\MiXeD",FSH_CD,"A:\\MiXeD",0);
    expect("ChDiR A:\\MiXeD",FSH_CD,"A:\\MiXeD",0);
    expect("ECHO MiXeD",FSH_ECHO,"MiXeD",0);
    expect("PATH=B:\\BIN",FSH_EXTERNAL,"PATH=B:\\BIN",0);
    expect("help \t",FSH_HELP,"",0);
    expect("exit",FSH_EXIT,"",0);
    expect("exit 0",FSH_INVALID,"",0);
    expect("help x",FSH_INVALID,"",0);
    expect("B:",FSH_DRIVE,"",1);
    expect(" b: \t",FSH_DRIVE,"",1);
    expect("z:",FSH_DRIVE,"",25);
    expect("B: other",FSH_INVALID,"",0);
    expect("b:CAPP.X one",FSH_EXTERNAL,"b:CAPP.X one",0);
    expect("echo \\*",FSH_ECHO,"\\*",0);
    expect("echo a\\ ",FSH_ECHO,"a\\ ",0);
    expect("echo *",FSH_ECHO,"*",0);
    expect("echoes *",FSH_EXTERNAL,"echoes *",0);
    expect("pwd",FSH_PWD,"",0);
    expect(" \tpwd \t",FSH_PWD,"",0);
    expect("pwd extra",FSH_PWD,"extra",0);
    expect("pwdish",FSH_EXTERNAL,"pwdish",0);
    expect("cd",FSH_CD,"",0);
    expect("CD..",FSH_CD,"..",0);
    expect("CHDIR..",FSH_CD,"..",0);
    expect("CD\\",FSH_CD,"\\",0);
    expect("CD.X",FSH_EXTERNAL,"CD.X",0);
    expect("cd \t B:\\MiXeD ",FSH_CD,"B:\\MiXeD",0);
    expect("path",FSH_PATH,"",0);
    expect("path B:\\BIN;B:\\Tools",FSH_PATH,"B:\\BIN;B:\\Tools",0);
    expect("set MiXeD=Alpha Beta",FSH_SET,"MiXeD=Alpha Beta",0);
    expect("set path=",FSH_SET,"path=",0);
    expect("APP.X\nNEXT.X",FSH_INVALID,"",0);
    expect("APP.X\177",FSH_INVALID,"",0);
    expect(NULL,FSH_INVALID,"",0);
    assert(fsh_parse("x",NULL)==FSH_INVALID);
    for(i=0;i<FSH_LINE_BYTES;++i) line[i]='a';
    line[FSH_LINE_BYTES]=0;
    expect(line,FSH_EXTERNAL,line,0);
    line[FSH_LINE_BYTES]='a';line[FSH_LINE_BYTES+1]=0;
    expect(line,FSH_INVALID,"",0);
    {
        char unterminated[FSH_LINE_BYTES+1];struct fsh_request request;
        memset(unterminated,'A',sizeof unterminated);
        assert(fsh_parse(unterminated,&request)==FSH_INVALID);
    }
    strcpy(namevalue,"MiXeD=Alpha Beta=Gamma");
    assert(!fsh_assignment(namevalue,&name,&value));
    assert(!strcmp(name,"MiXeD") && !strcmp(value,"Alpha Beta=Gamma"));
    strcpy(namevalue,"path=");
    assert(!fsh_assignment(namevalue,&name,&value));
    assert(!strcmp(name,"path") && !*value);
    strcpy(namevalue,"_a9=X");assert(!fsh_assignment(namevalue,&name,&value));
    strcpy(namevalue,"=value");assert(fsh_assignment(namevalue,&name,&value)<0);
    strcpy(namevalue,"9name=value");assert(fsh_assignment(namevalue,&name,&value)<0);
    strcpy(namevalue,"bad name=value");assert(fsh_assignment(namevalue,&name,&value)<0);
    strcpy(namevalue,"path");assert(fsh_assignment(namevalue,&name,&value)<0);
    assert(fsh_assignment(NULL,&name,&value)<0);
    assert(fsh_assignment(namevalue,NULL,&value)<0);
    {
        struct {unsigned before;unsigned char bytes[FSH_BUFFER_BYTES];unsigned after;} env;
        memset(&env,0xa5,sizeof env);env.before=0x12345678U;env.after=0xdeadbeefU;
        fsh_environment_init(env.bytes);
        assert(env.before==0x12345678U && env.after==0xdeadbeefU);
        assert(env.bytes[0]==0 && env.bytes[1]==0 && env.bytes[2]==2 && env.bytes[3]==0);
        for(i=4;i<FSH_BUFFER_BYTES;++i) assert(env.bytes[i]==0);
    }
    return 0;
}
