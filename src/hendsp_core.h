/* Independent public conversion-row control; no FEP engine or OS work map. */
#ifndef FUMAN_HENDSP_CORE_H
#define FUMAN_HENDSP_CORE_H
struct hendsp_state {
    unsigned owner[3], x[3], width[3];
    unsigned mode_saved, candidate_saved;
};
struct hendsp_ops {
    void (*save)(unsigned slot,unsigned x,unsigned width);
    void (*restore)(unsigned slot,unsigned x,unsigned width);
    void (*put)(unsigned attribute,unsigned x,unsigned width,const char *text);
    void (*finish_input)(unsigned width);
};
static unsigned hendsp_span(unsigned columns)
{ return columns>=16 && columns<=128 ? columns-16 : 80; }
static int hendsp_control(struct hendsp_state *s,unsigned mode,unsigned position,
    const unsigned char *text,unsigned owner,unsigned columns,const struct hendsp_ops *ops)
{
    unsigned group,span=hendsp_span(columns),width,x,n;
    char clipped[129];
    mode&=65535U;position&=65535U;
    if(mode>11) return -1;
    group=mode/4;width=group ? span : 16;x=group ? 0 : span;
    if(!(mode&3)) {
        if(group!=1 && !(group ? s->candidate_saved : s->mode_saved)) {
            ops->save(group,group ? x : 0,group ? width : span+16);
            if(group) s->candidate_saved=1;else s->mode_saved=1;
        }
        s->owner[group]=owner;s->x[group]=group ? x : 0;
        s->width[group]=group ? width : span+16;
        if(group!=1) ops->put(3,group ? x : 0,group ? width : span+16,"");
        return (int)width;
    }
    if((mode&3)==3) {
        if(group==1) {
            if(position<span) ops->put(3,position,span-position,"");
        } else if(group ? s->candidate_saved : s->mode_saved) {
            ops->restore(group,s->x[group],s->width[group]);
            if(group) s->candidate_saved=0;else s->mode_saved=0;
            s->owner[group]=0;
        }
        return 0; /* D0 for close/restore is unspecified by the public ABI. */
    }
    /* Preserve observed word results outside the mode window, without any
       out-of-window rendering or access to the caller's text pointer. */
    if(!group && position>16) return (int)((position-span)&65535U);
    if(position>=width) return (int)position;
    if(!text) return -13;
    for(n=0;n<width-position && text[n];++n) clipped[n]=(char)text[n];
    clipped[n]=0;
    if(n) ops->put((mode&3)==2 ? 11 : 3,x+position,n,clipped);
    return (int)(position+n);
}
static void hendsp_finish(struct hendsp_state *s,unsigned owner,int keep,
    const struct hendsp_ops *ops)
{
    if(keep || !owner) return;
    if(s->candidate_saved && s->owner[2]==owner) {
        ops->restore(2,s->x[2],s->width[2]);s->candidate_saved=0;s->owner[2]=0;
    }
    if(s->mode_saved && s->owner[0]==owner) {
        ops->restore(0,s->x[0],s->width[0]);s->mode_saved=0;s->owner[0]=0;
    }
    if(s->owner[1]==owner) {
        if(s->width[1]) ops->finish_input(s->width[1]);
        s->owner[1]=0;
    }
}
#endif
