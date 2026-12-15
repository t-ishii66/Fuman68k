#ifndef FUMAN_TASK_MEMORY_H
#define FUMAN_TASK_MEMORY_H
#define TASK_MEMORY_LIMIT 32U
struct task_memory_view {
    unsigned char *bytes;
    unsigned start, end, head, active;
};
void task_memory_reset(void);
unsigned task_memory_create(unsigned id, unsigned char *bytes, unsigned start,
                            unsigned length, unsigned initial, unsigned owner);
int task_memory_active(unsigned id);
int task_memory_view(unsigned id, struct task_memory_view *view);
unsigned task_memory_containing(unsigned address);
unsigned task_memory_alloc(unsigned id, unsigned mode, unsigned size, unsigned owner);
unsigned task_memory_free(unsigned id, unsigned body, unsigned owner);
unsigned task_memory_resize(unsigned id, unsigned body, unsigned size, unsigned owner);
int task_memory_release_task(unsigned id);
unsigned task_memory_block_end(unsigned id, unsigned process);
unsigned task_memory_parent(unsigned id, unsigned process);
int task_memory_split(unsigned id, unsigned block, unsigned prefix, unsigned *process);
int task_memory_prepare_keep(unsigned id, unsigned process, unsigned requested, unsigned *effective);
int task_memory_finish(unsigned id, unsigned process, int keep, unsigned length);
#endif
