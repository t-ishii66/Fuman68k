#ifndef FUMAN_EXEC_H
#define FUMAN_EXEC_H
/* Register inputs to the assembly user-mode entry, all guest addresses. */
struct exec_start { unsigned psp, end, command, environment, entry, usp, ssp; };
/* Assembly resume ABI: SP at 0, USP at 4; chain retained until cleanup. */
struct exec_context {
    unsigned saved_sp, saved_usp;
    struct exec_context *previous;
    unsigned depth;
};
void exec_record_result(unsigned result);
int dos_wait(void);
void exec_environment_begin(void);
unsigned char *exec_root_environment(void);
int exec_normal_exit(unsigned target);
int dos_exec(unsigned mode, const char *name, const unsigned char *command,
             const unsigned char *environment);
#endif
