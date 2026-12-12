/* Boot-lifetime EXEC frames, reserved before CONFIG DEVICE initialization. */
#ifndef FUMAN_EXEC_WORKSPACE_H
#define FUMAN_EXEC_WORKSPACE_H
unsigned exec_workspace_bytes(void);
/* Target storage is at least bytes(), four-byte aligned, and remains reserved
 * until reset. Rebinding is rejected. Missing/invalid storage returns -8. */
int exec_workspace_begin(void *storage,unsigned bytes);
#endif
