/* Public KEYCTRL state/group operations, measured over all status bits. */
#ifndef FUMAN_KEYBOARD_CONTROL_H
#define FUMAN_KEYBOARD_CONTROL_H
static int keyboard_control_status(unsigned mode,unsigned argument,
    int (*invoke)(unsigned,unsigned,unsigned,const char *))
{
    unsigned bits;
    if(mode==4)return invoke(13,4,argument&255U,0); /* Public D0 is unspecified. */
    if(mode==3)return invoke(4,argument&65535U,0,0);
    if(mode!=2)return -1;
    bits=(unsigned)invoke(2,0,0,0);
    return (int)((bits&0xffff00ffU)|((bits>>4)&0x0f00U));
}
#endif
