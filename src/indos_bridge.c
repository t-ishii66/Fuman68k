/* Original public INDOS view. Retry fields deliberately report actual no-auto-retry
 * policy (0/0), not XC20 defaults 3/100. This remaining mismatch is explicit. */
#include "indos_view.h"
extern int dos_verifyg(void);
extern unsigned dos_break_mode(void);
extern int dos_curdrv(void);
static struct indos_view live;
static int configured;
static void refresh(void)
{
    if(!configured) {
        const struct indos_policy policy={0,0,0,0};
        indos_configure(&live,&policy);configured=1;
    }
    /* BREAKCK mapping is inferred, not validated by reading Human OS memory. */
    indos_refresh(&live,(unsigned short)dos_verifyg(),dos_break_mode()!=2U,
                   (unsigned)dos_curdrv());
}
static struct indos_cookie *cookie(void *node)
{ return (struct indos_cookie *)((unsigned char *)node+4); }
void indos_node_enter(void *node,unsigned opcode)
{
    /* Architectural frame count cannot reach 65535 on supported RAM/SSP.
       Failure is still non-destructive; integration must reject impossible SP. */
    refresh();(void)indos_enter(&live,opcode,cookie(node));
}
void indos_node_alias(void *node,unsigned opcode)
{ refresh();*cookie(node)=indos_save(&live);cookie(node)->current_command=(unsigned char)opcode; }
void indos_node_reselect(void *node,unsigned opcode)
{
    struct indos_cookie selected=*cookie(node);
    (void)opcode;
    selected.level=(unsigned short)(selected.level+1);
    selected.command=selected.current_command;
    indos_restore(&live,&selected);refresh();
}
void indos_node_leave(void *node,unsigned opcode)
{ (void)opcode;indos_restore(&live,cookie(node));refresh(); }
unsigned indos_suspend(void)
{
    struct indos_cookie c=indos_save(&live);
    indos_idle(&live);refresh();return ((unsigned)c.level<<8)|c.command;
}
void indos_resume(unsigned saved)
{
    struct indos_cookie c;
    c.level=(unsigned short)(saved>>8);c.command=(unsigned char)saved;c.current_command=c.command;
    indos_restore(&live,&c);refresh();
}
void indos_reset(void) { indos_idle(&live);refresh(); }
unsigned indos_level(void) { return indos_word(&live,0); }
unsigned long dos_indosflg(void) { refresh();return (unsigned long)live.bytes; }
