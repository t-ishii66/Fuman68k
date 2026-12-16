/* Host test boundary for the public DOS binary-file calls used by KCONV. */
#ifndef KCONV_HOST_DOS_H
#define KCONV_HOST_DOS_H
#include <stdint.h>
int _dos_open(const char *, int);
int _dos_newfile(const char *, int);
int _dos_read(int, void *, unsigned);
int _dos_write(int, const void *, unsigned);
int32_t _dos_seek(int, int32_t, int);
int _dos_close(int);
int _dos_delete(const char *);
int _dos_print(const char *);
#endif
