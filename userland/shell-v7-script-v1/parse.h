/* Independently authored, literal command classifier for the SHELL.X skeleton.
 * Rich Unix parsing belongs to a later userland layer, not the DOS kernel. */
#ifndef FUMAN_USERLAND_SHELL_PARSE_H
#define FUMAN_USERLAND_SHELL_PARSE_H
#define FSH_LINE_BYTES 255U
#define FSH_BUFFER_BYTES 512U

enum fsh_kind {
    FSH_INVALID, FSH_EMPTY, FSH_EXTERNAL, FSH_HELP, FSH_EXIT,
    FSH_DRIVE, FSH_CD, FSH_PATH, FSH_SET, FSH_PWD, FSH_ECHO
};
struct fsh_request {
    enum fsh_kind kind;
    unsigned drive;
    char text[FSH_LINE_BYTES+1];
};
static inline int fsh_space(unsigned char c) { return c==' ' || c=='\t'; }
static inline int fsh_word(const char *p,unsigned n,const char *word)
{
    unsigned i;
    for(i=0;i<n;++i) if(!word[i] || p[i]!=word[i]) return 0;
    return !word[n];
}
/* Human command keywords ignore ASCII case; path/argument bytes never do. */
static inline int fsh_keyword(const char *p,unsigned n,const char *word)
{
 unsigned i;for(i=0;i<n;++i){unsigned c=(unsigned char)p[i];if(c>='A'&&c<='Z')c+=32;if(!word[i]||c!=(unsigned char)word[i])return 0;}return !word[n];
}
static inline enum fsh_kind fsh_parse(const char *line,struct fsh_request *out)
{
    unsigned n=0,start,end,argument,last,i;
    enum fsh_kind kind;
    if(!out) return FSH_INVALID;
    out->kind=FSH_INVALID;out->drive=0;out->text[0]=0;
    if(!line) return FSH_INVALID;
    while(n<=FSH_LINE_BYTES && line[n]) {
        unsigned char c=(unsigned char)line[n];
        if((c<32 && c!='\t') || c==127) return FSH_INVALID;
        ++n;
    }
    if(n>FSH_LINE_BYTES) return FSH_INVALID;
    start=0;while(start<n && fsh_space((unsigned char)line[start])) ++start;
    if(start==n) {out->kind=FSH_EMPTY;return out->kind;}
    end=start;while(end<n && !fsh_space((unsigned char)line[end])) ++end;
    argument=end;while(argument<n && fsh_space((unsigned char)line[argument])) ++argument;
    if(end-start==2 && line[start+1]==':' &&
       ((line[start]>='A' && line[start]<='Z') || (line[start]>='a' && line[start]<='z'))) {
        if(argument!=n) return FSH_INVALID;
        out->drive=(unsigned)((unsigned char)line[start] & 0xdfU)-'A';
        out->kind=FSH_DRIVE;return out->kind;
    }
    /* COMMAND-style CD.. / CD\ / CHDIR.., without changing cd.x lookup. */
    for(i=0;i<2;++i){unsigned length=i?5U:2U;const char *word=i?"chdir":"cd";
        if(end-start>length&&fsh_keyword(line+start,length,word)&&
           (line[start+length]=='\\'||line[start+length]=='/'||
            (end-start==length+2&&line[start+length]=='.'&&line[start+length+1]=='.'))){
            argument=start+length;end=argument;break;
        }
    }
    if(fsh_keyword(line+start,end-start,"help")) kind=FSH_HELP;
    else if(fsh_keyword(line+start,end-start,"exit")) kind=FSH_EXIT;
    else if(fsh_keyword(line+start,end-start,"echo")) kind=FSH_ECHO;
    else if(fsh_keyword(line+start,end-start,"pwd")) kind=FSH_PWD;
    else if(fsh_keyword(line+start,end-start,"cd")||fsh_keyword(line+start,end-start,"chdir")) kind=FSH_CD;
    else if(fsh_keyword(line+start,end-start,"path")) kind=FSH_PATH;
    else if(fsh_keyword(line+start,end-start,"set")) kind=FSH_SET;
    else kind=FSH_EXTERNAL;
    if((kind==FSH_HELP || kind==FSH_EXIT) && argument!=n) return FSH_INVALID;
    if(kind==FSH_EXTERNAL) {
        /* Preserve argument case, slash, spacing and trailing bytes for DOS2. */
        for(i=start;i<n;++i) out->text[i-start]=line[i];
        out->text[n-start]=0;
    } else if(kind==FSH_ECHO) {
        for(i=argument;i<n;++i)out->text[i-argument]=line[i];
        out->text[n-argument]=0;
    } else {
        last=n;while(last>argument && fsh_space((unsigned char)line[last-1])) --last;
        for(i=argument;i<last;++i) out->text[i-argument]=line[i];
        out->text[last-argument]=0;
    }
    out->kind=kind;return kind;
}
static inline int fsh_assignment(char *text,char **name,char **value)
{
    unsigned i;
    unsigned char c;
    if(!text || !name || !value) return -13;
    c=(unsigned char)text[0];
    if(!((c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_')) return -13;
    for(i=1;text[i] && text[i]!='=';++i) {
        c=(unsigned char)text[i];
        if(!((c>='a' && c<='z') || (c>='A' && c<='Z') ||
             (c>='0' && c<='9') || c=='_')) return -13;
    }
    if(text[i]!='=') return -13;
    text[i]=0;*name=text;*value=text+i+1;return 0;
}
static inline void fsh_environment_init(unsigned char environment[FSH_BUFFER_BYTES])
{
    unsigned i;
    for(i=0;i<FSH_BUFFER_BYTES;++i) environment[i]=0;
    environment[2]=FSH_BUFFER_BYTES>>8;
    environment[3]=FSH_BUFFER_BYTES & 255U;
}
#endif
