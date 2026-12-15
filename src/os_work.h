/* Bounded compatibility reflection of six published OS work entries. */
#ifndef FUMAN_OS_WORK_H
#define FUMAN_OS_WORK_H
#define OS_WORK_BASE 0x1c00UL
#define OS_WORK_BYTES 0x2cU
void os_work_refresh(void);
/* Constant-time publication after a scheduler selects a known live PSP. */
void os_work_task_select(unsigned current);
/* Synchronize before allocator mutation: accept only validated boot-anchor
 * upper-end reservation during INIT; restore other writes and return -13. */
int os_work_memory_sync(void);
/* Begin publishes canonical values without inspecting pre-existing bytes.
 * Refreshes during INIT check the old publication before replacing it. */
void os_work_init_begin(void);
/* Synchronize the final publication; return -13 for any invalid INIT write. */
int os_work_init_end(void);
#endif
