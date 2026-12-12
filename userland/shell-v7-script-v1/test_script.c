#include <assert.h>
#include <stdio.h>
#include "script.h"
static struct ss_engine e;
static char source[16385],logbuf[4096],var[256];static int calls;static char long_value[300];
static const char *get(const char *n,void *c){(void)c;return !strcmp(n,"LONG")?long_value:!strcmp(n,"item")?var:!strcmp(n,"HOME")?"B:\\WORK\\HELLO":"";}
static int set(const char *n,const char *v,void *c){(void)c;assert(!strcmp(n,"item"));strcpy(var,v);return 0;}
static int run(struct ss_words *w,void *c){int i;(void)c;++calls;if(!strcmp(w->s[0],"false"))return 1;if(!strcmp(w->s[0],"true"))return 0;for(i=0;i<w->n;++i){assert(strlen(logbuf)+strlen(w->s[i])+2<sizeof logbuf);strcat(logbuf,"[");strcat(logbuf,w->s[i]);strcat(logbuf,"]");}strcat(logbuf,"\n");return !strcmp(w->s[0],"fail")?7:0;}
static int parse(const char *s){static char *args[]={"demo.sh","yes","two words"};memset(&e,0,sizeof e);strcpy(source,s);logbuf[0]=var[0]=0;calls=0;e.argc=3;e.argv=args;e.run=run;e.get=get;e.set=set;return ss_parse(&e,source);}
static int eval(const char *s){assert(parse(s)==0);return ss_run(&e);}
int main(void){
 memset(long_value,'x',sizeof long_value-1);
 assert(eval("print $LONG\n")<0&&calls==0);
 assert(eval("if false\nthen\nprint $LONG\nfi\n")==0);
 assert(eval("#!/bin/sh\r\n# comment\nprint '$1' \"$1\" $2 $# $0 $HOME #end\n")==0);
 assert(!strcmp(logbuf,"[print][$1][yes][two words][2][demo.sh][B:\\WORK\\HELLO]\n"));
 assert(eval("fail\nprint $?\nexit 23\nprint never\n")==23&&strstr(logbuf,"[print][7]")&&!strstr(logbuf,"never"));
 assert(eval("false\nexit\n")==1);
 assert(eval("if false\nthen\nprint no\nfi\n")==0);
 assert(eval("false\nfor item in\ndo\nprint no\ndone\n")==0);
 assert(eval("if true\nthen\nprint yes\nelse\nprint no\nfi\n")==0&&!strcmp(logbuf,"[print][yes]\n"));
 assert(eval("if false\nthen\nprint no\nelse\nif true\nthen\nprint yes\nfi\nfi\n")==0&&!strcmp(logbuf,"[print][yes]\n"));
 assert(eval("for item in one 'two words'\ndo\nif true\nthen\nprint \"$item\"\nfi\ndone\n")==0&&!strcmp(logbuf,"[print][one]\n[print][two words]\n"));
 assert(eval("for item in\ndo\nprint no\ndone\nprint done\n")==0&&!strcmp(logbuf,"[print][done]\n"));
 assert(eval("print B:\\WORK\\HELLO \"B:\\BIN\" '*' \\*\n")==0&&strstr(logbuf,"[B:\\WORK\\HELLO][B:\\BIN][*][*]"));
 assert(parse("print mustnotrun\nprint x | other\n")<0&&calls==0&&e.error_line==2);
 assert(parse("if true\nprint wrong\nfi\n")<0);assert(parse("else\n")<0);assert(parse("if exit\nthen\nprint no\nfi\n")<0);assert(parse("! false\n")<0);assert(parse("for item nope\ndo\ndone\n")<0);
 assert(parse("print $(pwd)\n")<0);assert(parse("while true\n")<0);assert(parse("print 'unterminated\n")<0);
 assert(eval("exit 256\n")<0);assert(eval("exit nope\n")<0);
 assert(parse("for item in a b c d e f g h i j k l m n o p\ndo\nfor item in a b c d e f g h i j k l m n o p\ndo\nfor item in a b c d e f g h i j k l m n o p\ndo\ntrue\ndone\ndone\ndone\n")==0);assert(ss_run(&e)<0&&e.steps==4097);
 puts("PASS script lexical expansion/CRLF/parse-before-run/nested blocks/finite budget/status");return 0;
}
