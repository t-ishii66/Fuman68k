#ifndef FSH_HOST_DOS_H
#define FSH_HOST_DOS_H
struct dos_psp {char *env;};
struct dos_inpptr {unsigned char max,length;char buffer[256];};
struct dos_filbuf {unsigned char reserved[21],atr;unsigned short time,date;unsigned int filelen;char name[23];};
int _dos_chmod(const char *,int);
int _dos_files(struct dos_filbuf *,const char *,int);
int _dos_nfiles(struct dos_filbuf *);
void _dos_print(const char *);
struct dos_psp *_dos_getpdb(void);
int _dos_curdrv(void);int _dos_curdir(int,char *);int _dos_chgdrv(int);int _dos_chdir(const char *);
int _dos_setenv(const char *,const char *,const char *);int _dos_getenv(const char *,const char *,char *);
int _dos_exec2(int,char *,const char *,const char *);
int _dos_dup(int);int _dos_close(int);int _dos_dup2(int,int);int _dos_gets(struct dos_inpptr *);
int _dos_open(const char *,int);int _dos_read(int,void *,int);
#endif
