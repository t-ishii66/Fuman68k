/* Public DPB encoding, independent of the filesystem's allocation bounds. */
#ifndef FUMAN_DPB_H
#define FUMAN_DPB_H
#define DPB_BYTES 94U
static void dpb_word(unsigned char *p, unsigned value)
{ p[0]=(unsigned char)(value>>8);p[1]=(unsigned char)value; }
static void dpb_long(unsigned char *p, unsigned long value)
{ dpb_word(p,(unsigned)(value>>16));dpb_word(p+2,(unsigned)value); }
static unsigned long dpb_read_long(const unsigned char *p)
{ return ((unsigned long)p[0]<<24)|((unsigned long)p[1]<<16)|((unsigned long)p[2]<<8)|p[3]; }
static unsigned dpb_drive(unsigned drive, unsigned current)
{ drive&=65535U;return drive ? (drive-1U)&255U : current; }
/* Selected public 2HD profile only. The public 1224 is not a legal FAT
 * cluster bound: the filesystem independently retains its limit of 1222.
 * Tail bytes after the path terminator belong to the caller and stay intact.
 * Preflight the entire path before writing anything. */
static int dpb_encode(unsigned char *out,unsigned unit,const char *path,
    unsigned cluster,unsigned long driver,unsigned long next)
{
    unsigned n=0,i;
    while(n<62U && path[n]) ++n;
    if(n==62U || unit>=4U) return -13;
    for(i=0;i<30U;++i) out[i]=0;
    out[0]=out[1]=(unsigned char)unit;
    dpb_word(out+2,1024);dpb_word(out+6,1);
    out[8]=out[9]=2;dpb_word(out+10,192);
    dpb_word(out+12,11);dpb_word(out+14,1224);dpb_word(out+16,5);
    dpb_long(out+18,driver);out[22]=254;out[23]=255;
    dpb_long(out+24,next);dpb_word(out+28,cluster);
    out[30]='\\';
    for(i=0;i<n;++i) out[31+i]=(unsigned char)path[i];
    i=31+n;if(n) out[i++]='\\';out[i]=0;
    return 0;
}
#endif
