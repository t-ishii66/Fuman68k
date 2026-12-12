#ifndef FUMAN_PROCESS_VECTORS_H
#define FUMAN_PROCESS_VECTORS_H
/* Process-local public slots. Global CPU/IOCS/DOS vectors are handled separately. */
static inline int process_vector_offset(unsigned selector)
{
    return selector>=0xfff0U && selector<=0xfff2U ?
        0x14+(int)(selector-0xfff0U)*4 : -1;
}
static inline int process_vector_get(const unsigned char *psp,unsigned selector)
{
    int o=process_vector_offset(selector);
    if(o<0) return -1;
    return (int)(((unsigned)psp[o]<<24)|((unsigned)psp[o+1]<<16)|
                 ((unsigned)psp[o+2]<<8)|psp[o+3]);
}
static inline int process_vector_set(unsigned char *psp,unsigned selector,unsigned value)
{
    int o=process_vector_offset(selector),previous;
    if(o<0) return -1;
    previous=process_vector_get(psp,selector);
    psp[o]=value>>24;psp[o+1]=value>>16;psp[o+2]=value>>8;psp[o+3]=value;
    return previous;
}
#endif
