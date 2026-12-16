/* Own bare-ls fast path, public DOS FILES/NFILES only. */
#ifndef FSH_LS_BUILTIN_H
#define FSH_LS_BUILTIN_H
static inline int fsh_bare_ls(const char *p)
{
 while(*p==' '||*p=='\t')++p;
 if(p[0]!='l'||p[1]!='s')return 0;
 p+=2;while(*p==' '||*p=='\t')++p;
 return !*p;
}
/* Recognize only current-directory forms; other options/operands use LS.X. */
static inline int fsh_ls_options(const char *p)
{
 int flags=4;
 while(*p==' '||*p=='\t')++p;
 if(p[0]!='l'||p[1]!='s'||(p[2]&&p[2]!=' '&&p[2]!='\t'))return -1;
 p+=2;
 for(;;){
  while(*p==' '||*p=='\t')++p;
  if(!*p)return flags;
  if(*p++!='-'||!*p||*p==' '||*p=='\t')return -1;
  while(*p&&*p!=' '&&*p!='\t'){
   if(*p=='l')flags|=1;
   else if(*p=='F')flags|=2;
   else return -1;
   ++p;
  }
 }
}
static inline void fsh_ls_number(unsigned value,unsigned width,char pad)
{
 char digits[11],text[12];unsigned n=0,i=0;
 do{digits[n++]=(char)('0'+value%10);value/=10;}while(value);
 while(width>n){text[i++]=pad;--width;}
 while(n)text[i++]=digits[--n];
 text[i]=0;_dos_print(text);
}
static inline void fsh_ls_long(const struct dos_filbuf *e)
{
 char attributes[6];
 attributes[0]=(e->atr&16)?'d':'-';attributes[1]='r';
 attributes[2]=(e->atr&1)?'-':'w';attributes[3]=' ';attributes[4]=0;
 _dos_print(attributes);fsh_ls_number(e->filelen,10,' ');_dos_print(" ");
 fsh_ls_number(1980+(e->date>>9),4,'0');_dos_print("-");
 fsh_ls_number((e->date>>5)&15,2,'0');_dos_print("-");
 fsh_ls_number(e->date&31,2,'0');_dos_print(" ");
 fsh_ls_number(e->time>>11,2,'0');_dos_print(":");
 fsh_ls_number((e->time>>5)&63,2,'0');_dos_print(" ");
}
static inline int fsh_ls_executable(const char *name,unsigned n)
{
 return n>2&&name[n-2]=='.'&&(name[n-1]=='X'||name[n-1]=='x'||name[n-1]=='R'||name[n-1]=='r');
}
static inline void fsh_ls_search_error(int status)
{
 static const char digits[]="0123456789ABCDEF";char value[11];unsigned i,v=(unsigned)status;
 for(i=0;i<8;++i)value[i]=digits[(v>>(28-i*4))&15];
 value[8]='\r';value[9]='\n';value[10]=0;
 _dos_print("ls: directory search failed ");_dos_print(value);
}
static inline int fsh_list_directory_options(int flags)
{
 struct dos_filbuf entry;char name[25];unsigned i;int status;
 status=_dos_files(&entry,"*.*",0x31);
 if(status==-2||status==-18)return 0;
 while(status>=0){
  if(!(entry.atr&0x0e)){
   for(i=0;i<sizeof entry.name && entry.name[i];++i){}
   if(i==sizeof entry.name){_dos_print("ls: invalid directory name\r\n");return 1;}
   if(i && !(entry.name[0]=='.' && (i==1 || (i==2&&entry.name[1]=='.')))){
    unsigned j;for(j=0;j<i;++j)name[j]=entry.name[j];
    if((entry.atr&0x10)&&(flags&6))name[i++]='/';
    else if((flags&2)&&fsh_ls_executable(name,i))name[i++]='*';
    name[i]=0;
    if(flags&1)fsh_ls_long(&entry);
    _dos_print(name);_dos_print("\r\n");
   }
  }
  status=_dos_nfiles(&entry);
 }
 if(status==-18||status==-2)return 0;
 fsh_ls_search_error(status);return 1;
}
static inline int fsh_list_directory(void){return fsh_list_directory_options(4);}
#endif
