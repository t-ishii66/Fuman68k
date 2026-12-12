/* Independent DEVICE-time DOS allocation; never an application heap. */
#ifndef FUMAN_DEVICE_MEMORY_H
#define FUMAN_DEVICE_MEMORY_H
void device_memory_configure(unsigned top);
int device_memory_clamp(unsigned top);
int device_memory_image_begin(unsigned declared,unsigned *base,unsigned *capacity);
/* Protected bootstrap context, separate from every loaded module's owner. */
unsigned device_memory_boot_process(unsigned environment);
int device_memory_work_view(unsigned current,unsigned *head,unsigned *end,unsigned *system_end);
void device_memory_init_enter(void);
void device_memory_init_leave(void);
unsigned device_memory_image_capacity(void);
int device_memory_image_protect(unsigned end);
int device_memory_image_finish(unsigned returned_end,int success);
unsigned device_memory_floor(void);
void device_memory_freeze(void);
int device_memory_active(void);
unsigned device_memory_malloc(unsigned mode,unsigned size);
unsigned device_memory_free(unsigned body);
unsigned device_memory_resize(unsigned body,unsigned size);
#endif
