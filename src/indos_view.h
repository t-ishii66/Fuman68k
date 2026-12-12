/* Original public XC20 p.212 prefix, read-only contract.
 * Caller owns lifecycle cookies; no allocation, recursion limit, OS-area reads.
 * DOS lifecycle is connected through indos_bridge.c. */
#ifndef FUMAN_INDOS_VIEW_H
#define FUMAN_INDOS_VIEW_H
struct indos_cookie { unsigned short level; unsigned char command,current_command; };
struct indos_policy {
    unsigned short retry_count,retry_centiseconds;
    unsigned char fat_from_first,ctrl_p;
};
struct indos_view { unsigned char bytes[14]; } __attribute__((aligned(2)));
static unsigned short indos_word(const struct indos_view *v,unsigned offset)
{ return (unsigned short)(((unsigned)v->bytes[offset]<<8)|v->bytes[offset+1]); }
static void indos_setword(struct indos_view *v,unsigned offset,unsigned short word)
{ v->bytes[offset]=(unsigned char)(word>>8);v->bytes[offset+1]=(unsigned char)word; }
static struct indos_cookie indos_save(const struct indos_view *v)
{
    struct indos_cookie c;
    c.level=indos_word(v,0);c.command=v->bytes[2];c.current_command=v->bytes[2];return c;
}
static void indos_restore(struct indos_view *v,const struct indos_cookie *c)
{ indos_setword(v,0,c->level);v->bytes[2]=c->command; }
static void indos_idle(struct indos_view *v)
{ indos_setword(v,0,0);v->bytes[2]=0; }
/* Lifecycle cookie is exclusively own kernel state, never inside public view. */
static int indos_enter(struct indos_view *v,unsigned opcode,struct indos_cookie *previous)
{
    unsigned short level=indos_word(v,0);
    if(level==65535U)return -1;
    *previous=indos_save(v);previous->current_command=(unsigned char)opcode;
    indos_setword(v,0,(unsigned short)(level+1));v->bytes[2]=(unsigned char)opcode;
    return 0;
}
/* Policy must come from actual configuration, not guessed Human private data.
 * No implicit default is supplied for currently unresolved policy consumers. */
static void indos_configure(struct indos_view *v,const struct indos_policy *p)
{
    v->bytes[3]=(unsigned char)(p->fat_from_first!=0);
    indos_setword(v,4,p->retry_count);indos_setword(v,6,p->retry_centiseconds);
    v->bytes[11]=(unsigned char)(p->ctrl_p!=0);
}
/* Refresh from authoritative public getters at every mutation/entry/return.
 * break_enabled must be a resolved 0/1 policy; BREAKCK's 0/1/2 is not passed raw.
 * Offset12 is system-reserved, initialized zero and otherwise never changed. */
static void indos_refresh(struct indos_view *v,unsigned short verify,
                          unsigned break_enabled,unsigned current_drive)
{
    indos_setword(v,8,verify);v->bytes[10]=(unsigned char)(break_enabled!=0);
    v->bytes[13]=(unsigned char)current_drive;
}
#endif
