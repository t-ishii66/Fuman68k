#ifndef FUMAN_MEMORY_H
#define FUMAN_MEMORY_H
unsigned dos_malloc(unsigned size);
unsigned dos_malloc2(unsigned mode,unsigned size);
unsigned dos_mfree(unsigned body);
unsigned dos_setblock(unsigned body,unsigned size);
unsigned dos_smalloc(unsigned mode,unsigned size);
unsigned dos_smfree(unsigned body);
unsigned dos_sprocess(unsigned id,unsigned start,unsigned length,unsigned initial);
int memory_task_inherit(unsigned id,unsigned parent);
int memory_task_release(unsigned id);
int memory_task_process_release(unsigned process);
#endif
