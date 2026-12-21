/* SPDX-License-Identifier: MIT. Mock only the public DOS utility interfaces. */
#ifndef BASE_TOOLS_DOS_H
#define BASE_TOOLS_DOS_H
#include <stdint.h>
struct dos_filbuf { unsigned char reserved[21],atr;unsigned short time,date;uint32_t filelen;char name[23]; };
int _dos_files(struct dos_filbuf *,const char *,int);
int _dos_nfiles(struct dos_filbuf *);
int _dos_chmod(const char *,int);
int _dos_open(const char *,int);
int _dos_close(int);
int _dos_read(int,char *,int);
int _dos_write(int,const char *,int);
int _dos_newfile(const char *,int);
int _dos_delete(const char *);
int _dos_rename(const char *,const char *);
int _dos_mkdir(const char *);
int _dos_rmdir(const char *);
struct dos_dpbptr {unsigned char drive,unit;unsigned short byte;unsigned char sec;};
int _dos_getdpb(int,struct dos_dpbptr *);
int _dos_curdrv(void);
int _dos_curdir(int,char *);
int _dos_ioctrlgt(int);
int _dos_inpout(int);
#endif
