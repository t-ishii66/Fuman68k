/* Original bounded pending-load ownership, separate from active EXEC frames. */
#ifndef FUMAN_PRELOAD_REGISTRY_H
#define FUMAN_PRELOAD_REGISTRY_H
#define PRELOAD_SLOTS 8U
struct preload_slot {
    unsigned state,psp,entry,program_end,command,environment,parent;
    unsigned char empty_command[2],empty_environment[16];
};
/* state 1 is pending, state 2 is executing and retains fallback storage. */
static void preload_forget(struct preload_slot *slots,unsigned body,unsigned owner)
{
    unsigned i;
    for(i=0;i<PRELOAD_SLOTS;++i)
        if(slots[i].state==1 && (body ? slots[i].psp+16==body : slots[i].parent==owner))
            slots[i].state=0;
}
static struct preload_slot *preload_available(struct preload_slot *slots)
{
    unsigned i;
    for(i=0;i<PRELOAD_SLOTS;++i) if(!slots[i].state) return slots+i;
    return 0;
}
static struct preload_slot *preload_find(struct preload_slot *slots,unsigned entry)
{
    unsigned i;
    for(i=0;i<PRELOAD_SLOTS;++i)
        if(slots[i].state==1 && slots[i].entry==entry) return slots+i;
    return 0;
}
#endif
