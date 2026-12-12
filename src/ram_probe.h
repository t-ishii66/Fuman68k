#ifndef FUMAN_RAM_PROBE_H
#define FUMAN_RAM_PROBE_H
/* Independent, bounded save/test/restore over caller-selected owned RAM slots.
 * Slot0 must be a known caller-owned RAM anchor. Reading accepted anchors
 * between write/read also rejects unimplemented space that echoes bus data.
 * No platform addresses or Human68k implementation are embedded here. */
#define RAM_PROBE_MAX_SLOTS 25U
typedef unsigned int ram_probe_word;
typedef char ram_probe_word_is_32[(sizeof(ram_probe_word)==4)?1:-1];
typedef int (*ram_probe_io)(void *context, unsigned long address,
                          ram_probe_word *value, int write);
enum ram_probe_stop {
    RAM_PROBE_FULL, RAM_PROBE_READ_FAULT, RAM_PROBE_WRITE_FAULT,
    RAM_PROBE_VERIFY_FAILED, RAM_PROBE_ALIAS, RAM_PROBE_INVALID
};
struct ram_probe_result {
    unsigned accepted;
    enum ram_probe_stop stop;
    unsigned restore_failed;
};
static inline ram_probe_word ram_probe_pattern(unsigned index)
{
    return 0xa55a0000U ^ (index * 0x101U);
}
static inline int ram_probe_restore(ram_probe_io io, void *context,
                                    unsigned long address, ram_probe_word saved)
{
    ram_probe_word check;
    if (io(context,address,&saved,1)) return 1;
    return io(context,address,&check,0) || check != saved;
}
static inline struct ram_probe_result ram_probe_slots(
    const unsigned long *slots, unsigned count, ram_probe_io io, void *context)
{
    struct ram_probe_result result={0,RAM_PROBE_FULL,0};
    ram_probe_word saved[RAM_PROBE_MAX_SLOTS];
    unsigned i,j,pass;
    if (!slots || !io || !count || count>RAM_PROBE_MAX_SLOTS) {
        result.stop=RAM_PROBE_INVALID;return result;
    }
    for(i=0;i<count;++i) if(slots[i]&3U) {
        result.stop=RAM_PROBE_INVALID;return result;
    }
    for(i=0;i<count;++i) {
        if(io(context,slots[i],&saved[i],0)) {
            result.stop=RAM_PROBE_READ_FAULT;break;
        }
        /* Two distinct writes reject read-only/open-bus constant values. */
        for(pass=0;pass<2;++pass) {
            ram_probe_word pattern=ram_probe_pattern(i),check;
            if(!pass) pattern=~pattern;
            if(io(context,slots[i],&pattern,1)) {
                result.stop=RAM_PROBE_WRITE_FAULT;break;
            }
            for(j=0;j<i;++j) {
                ram_probe_word anchor;
                if(io(context,slots[j],&anchor,0)) {
                    result.stop=RAM_PROBE_READ_FAULT;break;
                }
                if(anchor!=ram_probe_pattern(j)) {result.stop=RAM_PROBE_ALIAS;break;}
            }
            if(result.stop!=RAM_PROBE_FULL) break;
            if(io(context,slots[i],&check,0)) {
                result.stop=RAM_PROBE_READ_FAULT;break;
            }
            if(check!=pattern) {result.stop=RAM_PROBE_VERIFY_FAILED;break;}
        }
        if(result.stop!=RAM_PROBE_FULL) {
            if(ram_probe_restore(io,context,slots[i],saved[i])) result.restore_failed=1;
            break;
        }
        ++result.accepted;
    }
    /* Try every restoration even if one restoration itself fails. */
    for(j=result.accepted;j>0;--j)
        if(ram_probe_restore(io,context,slots[j-1],saved[j-1])) result.restore_failed=1;
    return result;
}
#endif
