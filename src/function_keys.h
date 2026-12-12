/* Public FNCKEY layout; no implementation or defaults copied from Human68k. */
#ifndef FUMAN_FUNCTION_KEYS_H
#define FUMAN_FUNCTION_KEYS_H
static int function_keys_transfer(unsigned mode, unsigned char *buffer,
    unsigned char *definitions)
{
    unsigned key=mode&255U, operation=(mode>>8)&255U, offset=0, length=712, i;
    if (operation>1 || key>32 || !buffer) return -1;
    if (key) {
        if (key<=20) {offset=(key-1U)*32U;length=32;}
        else {offset=640U+(key-21U)*6U;length=6;}
    }
    for (i=0;i<length;++i) {
        if (operation) definitions[offset+i]=buffer[i];
        else buffer[i]=definitions[offset+i];
    }
    return 0; /* Public return value is unspecified. */
}
#endif
