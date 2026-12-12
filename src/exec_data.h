/* Original bounded mode-0 input preparation, shared with host tests. */
#ifndef FUMAN_EXEC_DATA_H
#define FUMAN_EXEC_DATA_H
#include "layout.h"
/* Saved A0..A6 occupy the final seven register slots before the saved SR.
 * Derive their location from the frame definition, including lifecycle data. */
static inline void exec_loaded_registers(unsigned char *node,const unsigned values[5])
{
    unsigned i;
    unsigned char *destination=node+FUMAN_DOS_SR_OFFSET-7U*4U;
    for(i=0;i<5;++i) {
        unsigned value=values[i];
        destination[0]=(unsigned char)(value>>24);
        destination[1]=(unsigned char)(value>>16);
        destination[2]=(unsigned char)(value>>8);
        destination[3]=(unsigned char)value;
        destination+=4;
    }
}
#define EXEC_ENVIRONMENT_BYTES 4096U
#define EXEC_ROOT_ENVIRONMENT_BYTES 64U
struct exec_inputs {
    const unsigned char *command, *environment;
};
static void exec_empty_environment(unsigned char *out, unsigned size)
{
    unsigned i;
    for (i=0;i<size;i++) out[i]=0;
    out[0]=size>>24; out[1]=size>>16; out[2]=size>>8; out[3]=size;
}
/* Human68k mode 0 passes existing input blocks directly. The caller remains
 * suspended and owns their lifetime; child writes are visible to the parent.
 * NULL command/environment fallbacks are Fuman68k's current bounded policy. */
static int exec_prepare_inputs(struct exec_inputs *out,
    const unsigned char *command, const unsigned char *environment,
    unsigned char *empty_command, unsigned char *empty_environment)
{
    /* Public mode0/1 calls accept every unsigned count byte, through255.
     * Keep the caller-owned block and its contents unchanged. */
    if (environment) {
        unsigned size=((unsigned)environment[0]<<24)|((unsigned)environment[1]<<16)|
                      ((unsigned)environment[2]<<8)|environment[3];
        if (size<6 || size>EXEC_ENVIRONMENT_BYTES) return -13;
    }
    if (!command) { empty_command[0]=0; empty_command[1]=0; }
    if (!environment) exec_empty_environment(empty_environment,16);
    out->command=command ? command : empty_command;
    out->environment=environment ? environment : empty_environment;
    return 0;
}
#endif
