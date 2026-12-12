/* Resident CONFIG devices, separate from all application allocations. */
#ifndef FUMAN_DEVICE_RUNTIME_H
#define FUMAN_DEVICE_RUNTIME_H
#define DEVICE_RUNTIME_UNITS 4U
void device_runtime_boot(unsigned upper);
unsigned device_application_end(unsigned original);
unsigned device_application_base(void);
void device_runtime_report(void);
/* Called only for a DOS dispatch rejection; diagnostics omit call arguments. */
void device_runtime_unsupported(unsigned opcode);
void device_runtime_dos_error(unsigned opcode,unsigned result);
unsigned device_runtime_last_header(void);
/* Validated INIT-only upper-memory reservation; failure changes no ceiling. */
int device_runtime_lower_limit(unsigned upper);
void *device_runtime_alloc(unsigned bytes);
unsigned device_runtime_count(void);
unsigned device_runtime_drive(unsigned index);
unsigned device_runtime_unit(unsigned index);
const unsigned char *device_runtime_bpb(unsigned index);
unsigned long device_runtime_header(unsigned index);
unsigned char *device_runtime_dpb(unsigned index);
/* 0 unchanged, 2 changed/unknown (revalidate), negative request/transport error. */
int device_runtime_check(unsigned index);
int device_runtime_read(unsigned index,unsigned long sector,unsigned long count,unsigned char *out);
int device_runtime_write(unsigned index,unsigned long sector,unsigned long count,const unsigned char *in);
/* External raw character kind4..19; ordinary path0, found1, negative error. */
int device_runtime_name(const char *name,unsigned *kind,unsigned *info);
int device_runtime_char(unsigned kind,unsigned command,void *buffer,unsigned count);
int device_strategy_interrupt(void *,unsigned long,unsigned long,unsigned char *);
#endif
