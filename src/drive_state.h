/* Independent logical drive selection and mounted-volume identity.
 * The boot volume is logical A; remaining physical units retain their order.
 * A native-HDD profile reserves its FD1 adapter as the third logical drive. */
#ifndef FUMAN_DRIVE_STATE_H
#define FUMAN_DRIVE_STATE_H
struct drive_state { unsigned current, mounted; unsigned char physical[26]; };
static inline unsigned drive_default_physical(const struct drive_state *s,unsigned logical)
{
#ifdef FUMAN_HDD_BOOT
    if(s->mounted==2){if(logical==2)return 4;if(logical==4)return 1;}
#endif
    return !logical ? s->mounted : logical<=s->mounted ? logical-1U : logical;
}
static void drive_initialize(struct drive_state *s, unsigned boot)
{
    unsigned i;
    s->current=0;
    s->mounted=boot&3U;
    for(i=0;i<26U;++i) s->physical[i]=(unsigned char)drive_default_physical(s,i);
}
static int drive_change(struct drive_state *s, unsigned argument)
{
    unsigned drive = argument & 255U;
    if (drive < 26 && s->physical[drive] < 4) { s->current = drive; return 26; }
    return drive < 26 ? (int)drive : 26;
}
/* Keep the selected letter and all physical file identities stable. */
static inline unsigned drive_logical(const struct drive_state *s,unsigned physical)
{
    unsigned i;
    for(i=0;i<26U;++i) if(s->physical[i]==physical) return i;
    return 26U;
}
static inline int drive_exchange(struct drive_state *s,unsigned old,unsigned next)
{
    unsigned a,b,i;
    old&=65535U;next&=65535U;
    if(old==65535U && next==65535U) {
        a=s->physical[s->current];
        for(i=0;i<26U;++i) s->physical[i]=(unsigned char)drive_default_physical(s,i);
        return (int)a;
    }
    if(old>26U || next>26U) return -15;
    a=old ? old-1U : s->current;
    b=next ? next-1U : s->current;
    i=s->physical[a];s->physical[a]=s->physical[b];s->physical[b]=(unsigned char)i;
    return 0;
}
static unsigned drive_request_number(const struct drive_state *s, unsigned requested)
{
    if(!requested) return s->physical[s->current]+1U;
    return requested<=26U ? s->physical[requested-1U]+1U : requested;
}
static unsigned drive_requested(const struct drive_state *s, const char *name)
{
    unsigned c = (unsigned char)name[0];
    if (c && name[1] == ':') {
        if (c >= 'a' && c <= 'z') c -= 32;
        return c >= 'A' && c <= 'Z' ? s->physical[c-'A'] : 26;
    }
    return s->physical[s->current];
}
static int drive_mounted_path(const struct drive_state *s, const char *name)
{
    return drive_requested(s, name) == s->mounted ? 0 : -15;
}
#endif
