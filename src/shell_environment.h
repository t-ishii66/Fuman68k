/* Original monitor commands over its bounded, shell-owned environment. */
#ifndef FUMAN_SHELL_ENVIRONMENT_H
#define FUMAN_SHELL_ENVIRONMENT_H
#include "environment.h"
static int shell_environment(char *argument, unsigned char *environment,
    unsigned capacity, void (*emit)(const char *))
{
    unsigned size, i, start, end;
    unsigned char value[256];
    int result;
    if (!argument || !environment || !emit) return -13;
    for (i=0;i<=63 && argument[i];++i) {}
    if (i>63) return -13;
    size=((unsigned)environment[0]<<24)|((unsigned)environment[1]<<16)|
        ((unsigned)environment[2]<<8)|environment[3];
    if (size<6 || size>capacity) return -13;
    if (!*argument) {
        /* Validate the entire list before emitting its first entry. */
        for (start=4;start<size && environment[start];start=end+1) {
            for (end=start;end<size && environment[end];++end) {}
            if (end==size) return -13;
        }
        if (start==size) return -13;
        for (start=4;environment[start];start=end+1) {
            emit((const char *)environment+start); emit("\r\n");
            for (end=start;environment[end];++end) {}
        }
        return 0;
    }
    for (i=0;argument[i] && argument[i]!='=';++i) {}
    if (argument[i]) {
        argument[i]=0;
        result=environment_set(argument,environment,argument+i+1);
        argument[i]='=';
        return result;
    }
    result=environment_get(argument,environment,value);
    if (!result) {
        emit(argument); emit("="); emit((const char *)value); emit("\r\n");
    }
    return result;
}
#endif
