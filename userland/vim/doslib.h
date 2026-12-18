/* SPDX-License-Identifier: MIT. Original names forwarded to the public SDK ABI. */
#ifndef FUMAN_VIM_DOSLIB_H
#define FUMAN_VIM_DOSLIB_H
#include <x68k/dos.h>
#include <x68k/iocs.h>
#define NAMECKBUF dos_nameckbuf
#define NAMECK _dos_nameck
#define GETPDB _dos_getpdb
#define CURDIR _dos_curdir
#define CURDRV _dos_curdrv
#define CHMOD _dos_chmod
#define INPOUT _dos_inpout
#define CHANGE_PR _dos_change_pr
#define FNCKEYGT _dos_fnckeygt
#define FNCKEYST _dos_fnckeyst
#define WRITE _dos_write
#define PRINT _dos_print
#define B_COLOR _iocs_b_color
#define B_CONSOL _iocs_b_consol
#define B_PRINT _iocs_b_print
#define B_PUTC _iocs_b_putc
#define ONTIME() (_iocs_ontime().sec)
#define LOADEXEC(n,c,e) _dos_loadexec((n),(const struct dos_comline *)(c),(e))
#define PATHCHK(n,c,e) _dos_pathchk((n),(const struct dos_comline *)(c),(e))
#endif
