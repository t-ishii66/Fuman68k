#ifndef FSH_INVOCATION_H
#define FSH_INVOCATION_H
/* 0 interactive, 1 one exact command, -1 usage; never join surplus argv. */
static inline int fsh_invocation(int argc,char **argv,const char **command)
{
 const char *p;
 *command=0;
 if(argc==1)return 0;
 if(argc!=3||!argv||!argv[1]||!argv[2])return -1;
 p=argv[1];
 if(!((p[0]=='-'&&p[1]=='c')||(p[0]=='/'&&(p[1]=='c'||p[1]=='C')))||p[2])return -1;
 *command=argv[2];return 1;
}
#endif
