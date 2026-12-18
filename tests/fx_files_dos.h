/* SPDX-License-Identifier: MIT. Public DOS call mocks for the file browser. */
#ifndef FX_FILES_DOS_H
#define FX_FILES_DOS_H
struct dos_filbuf { unsigned char reserved[21],atr; unsigned short time,date; unsigned long filelen; char name[23]; };
int _dos_files(struct dos_filbuf *,const char *,int);
int _dos_nfiles(struct dos_filbuf *);
int _dos_open(const char *,int);
int _dos_close(int);
int _dos_newfile(const char *,int);
int _dos_read(int,char *,int);
int _dos_write(int,const char *,int);
int _dos_rename(const char *,const char *);
int _dos_mkdir(const char *);
#endif
