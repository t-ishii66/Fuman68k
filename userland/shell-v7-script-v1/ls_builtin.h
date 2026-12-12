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
static inline void fsh_ls_search_error(int status)
{
 static const char digits[]="0123456789ABCDEF";char value[11];unsigned i,v=(unsigned)status;
 for(i=0;i<8;++i)value[i]=digits[(v>>(28-i*4))&15];
 value[8]='\r';value[9]='\n';value[10]=0;
 _dos_print("ls: directory search failed ");_dos_print(value);
}
static inline int fsh_list_directory(void)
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
    if(entry.atr&0x10)name[i++]='/';
    name[i]=0;
    _dos_print(name);_dos_print("\r\n");
   }
  }
  status=_dos_nfiles(&entry);
 }
 if(status==-18||status==-2)return 0;
 fsh_ls_search_error(status);return 1;
}
#endif
