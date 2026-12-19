/* SPDX-License-Identifier: MIT */
#ifndef FX_FILES_UI_H
#define FX_FILES_UI_H
#include "terminal.h"
#include "layout.h"
#ifdef FXFILES_TEST
#include "../../tests/fx_files_dos.h"
#else
#include <x68k/dos.h>
#endif
#define FXFILES_ENTRIES 128
#define FXFILES_PATH 256
#define FXFILES_LINES FXL_FILES_LINES
struct fxfiles_entry { char name[23]; unsigned char directory; unsigned long size; };
struct fxfiles {
 char path[FXFILES_PATH],message[80],prompt[FXFILES_PATH],source[FXFILES_PATH];
 struct fxfiles_entry entries[FXFILES_ENTRIES];
 struct dos_filbuf search;
 unsigned count,selected,offset,dirty,scanning,started,truncated,prompt_mode,prompt_bytes;
 int input,output;
 unsigned copying,viewing,preview_bytes,revision;
 unsigned click_valid,click_index,click_revision;
 unsigned selection_only,selection_before;
 uint32_t click_tick;
 unsigned char preview[2048];
};
void fxfiles_init(struct fxfiles *);
/* One directory entry or one 512-byte copy step per call; never chdir. */
void fxfiles_step(struct fxfiles *);
void fxfiles_render(struct fxfiles *,struct fx_system *,fx_handle);
/* Returns 1 with a full pathname for Enter on a non-directory entry. */
int fxfiles_key(struct fxfiles *,unsigned raw,char *open_path,unsigned capacity);
int fxfiles_action(struct fxfiles *,unsigned action,char *,unsigned);
int fxfiles_click(struct fxfiles *,unsigned row,uint32_t ticks,char *,unsigned);
void fxfiles_select(struct fxfiles *,unsigned visible_row);
void fxfiles_close(struct fxfiles *);
#endif
