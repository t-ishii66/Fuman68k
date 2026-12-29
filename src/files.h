#ifndef FUMAN_FILES_H
#define FUMAN_FILES_H
#include "search_core.h"
#include "write_session.h"
void files_process_begin(unsigned process);
unsigned files_process_id(void);
void files_process_finish(void);
int dos_hendsp(unsigned mode,unsigned position,const unsigned char *text);
int dos_assign(unsigned mode,const char *name,char *output,unsigned flags);
void files_initialize(void);
unsigned files_boot_drive(void);
void files_device_attach(void);
void files_device_report(void);
int files_prepare(void);
int files_common_config_bytes(unsigned *bytes);
int files_write_prepare(void);
int files_reserve_clusters(unsigned long count, unsigned short tail, unsigned short *first);
int files_release_clusters(unsigned short first);
int files_write_failed(void);
int dos_namests(const char *name, unsigned char *buffer);
int dos_nameck(const char *name, unsigned char *buffer);
int dos_mkdir(const char *name);
int dos_rmdir(const char *name);
int dos_chdir(const char *name);
int dos_curdir(unsigned drive, char *buffer);
int dos_getdpb(unsigned drive, unsigned char *buffer);
const struct file_volume *files_volume(void);
int files_program_path(const char *name, char *canonical, unsigned *source_drive);
void files_finish(void);
int dos_create(const char *name, unsigned attribute);
int dos_newfile(const char *name, unsigned attribute);
int dos_lock(unsigned mode, unsigned handle, unsigned offset, unsigned length);
int dos_maketmp(char *name, unsigned attribute);
int dos_open(const char *name, unsigned mode);
int dos_rename(const char *old_name, const char *new_name);
int dos_delete(const char *name);
int dos_chmod(const char *name, unsigned attribute);
int dos_fatchk(const char *name, unsigned long address, unsigned length);
int dos_filedate(unsigned handle, unsigned stamp);
int dos_ioctrl(unsigned mode, unsigned handle);
int dos_ioctrl_set(unsigned handle, unsigned value);
int dos_close(unsigned handle);
int dos_dup0(unsigned source,unsigned target);
int dos_dup(unsigned handle);
int dos_dup2(unsigned source, unsigned target);
int dos_fgetc(unsigned handle);
int dos_fgets(unsigned char *buffer, unsigned handle);
int dos_fputc(unsigned character, unsigned handle);
int dos_fputs(const char *text, unsigned handle);
int dos_read(unsigned handle, unsigned char *destination, unsigned count);
int dos_output_access(unsigned handle);
int dos_cominp(void);
int dos_comout(unsigned character);
int dos_prnout(unsigned character);
int dos_fflush(void);
int dos_write(unsigned handle, const unsigned char *source, unsigned count);
int dos_seek(unsigned handle, int offset, unsigned mode);
int dos_files(unsigned char *result, const char *pattern, unsigned attribute);
int dos_nfiles(unsigned char *result);
int dos_curdrv(void);
int dos_drvxchg(unsigned old,unsigned next);
int dos_chgdrv(unsigned drive);
int dos_drvctrl(unsigned mode);
int dos_diskred(unsigned char *destination, unsigned drive, unsigned long sector,
    unsigned long count);
int dos_diskwrt(const unsigned char *source,unsigned drive,unsigned long sector,
    unsigned long count);
int dos_dskfre(unsigned drive, unsigned char *buffer);
int files_session_create(unsigned task);
int files_session_destroy(unsigned task);
int files_session_is_current(unsigned task);
int files_session_save(unsigned task);
int files_session_load(unsigned task);
#endif
