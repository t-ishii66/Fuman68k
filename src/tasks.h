/* Original implementation of the public background-task DOS interface. */
#ifndef FUMAN_TASKS_H
#define FUMAN_TASKS_H
#include <stdint.h>
#define TASK_LIMIT 32U
#define TASK_INFO_BYTES 116U
void tasks_initialize(unsigned ram_end);
int tasks_config_line(const unsigned char *line,unsigned bytes);
int tasks_config_finish(void);
unsigned dos_tasks(unsigned opcode,const unsigned char *args,unsigned char *node);
unsigned char *tasks_return(unsigned char *frame);
unsigned char *tasks_return_irq(unsigned char *frame);
void tasks_clock_tick(void);
unsigned task_current_id(void);
int task_id_valid(unsigned id);
int task_owned_by(unsigned id,unsigned process);
int task_id_error(unsigned id);
unsigned tasks_current_process(void);
unsigned task_ram_end(void);
int task_kill_request(unsigned id);
void tasks_process_exiting(unsigned process,int keep);
void tasks_abort_current(void);
void tasks_poll_idle(void);
void tasks_terminal_wait(unsigned delay);
void tasks_terminal_signal(unsigned id);
/* Target glue; host tests supply a checked guest-memory model instead. */
void *task_address(uint32_t address,uint32_t bytes,int write);
uint32_t task_address_value(const void *pointer);
uint32_t task_current_usp(void);
unsigned task_runtime_process(void);
unsigned task_runtime_dos_level(void);
void task_runtime_save(unsigned id);
void task_runtime_load(unsigned id);
void task_runtime_switch(unsigned from,unsigned to);
void task_runtime_release(unsigned id);
void task_runtime_free_process(unsigned owner);
void task_runtime_idle(void);
void task_runtime_cooperate(void);
void task_runtime_new(unsigned id,unsigned owner);
#endif
