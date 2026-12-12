/* Independent JOIN namespace routing from public ASSIGN60 observations. */
#ifndef FUMAN_ASSIGN_JOIN_CORE_H
#define FUMAN_ASSIGN_JOIN_CORE_H
#include "assign_drive_core.h"
/* A JOIN is keyed by its original source record; source is the namespace record. */
static int assign_join_install(struct assign_drive_table *table,unsigned logical,
    unsigned current,unsigned unit,unsigned namespace_drive,const char *root)
{
    int status;
    if(logical==namespace_drive) return -14;
    status=assign_drive_install(table,logical,current,unit,namespace_drive,root);
    if(!status) table->entry[logical].active=2;
    return status;
}
static unsigned assign_join_namespace(const struct assign_drive_table *table,unsigned logical)
{
    unsigned i;
    for(i=0;i<26;++i)
        if(table->entry[i].active==2 && table->entry[i].source==logical) return 1;
    return 0;
}
/* Compare complete components; an SJIS trailing byte is never ASCII folded. */
static unsigned assign_join_prefix(const char *root,const char *path)
{ return path_prefix_bytes(root,path); }
/* Longest complete nonempty mount prefix, independent of the current letter. */
static inline unsigned assign_join_match(const struct assign_drive_table *table,
    unsigned namespace_slot,const char *path)
{
    unsigned i,best=0,selected=26;
    for(i=0;i<26;++i) if(table->entry[i].active==2 && table->entry[i].source==namespace_slot) {
        unsigned length=assign_join_prefix(table->entry[i].root,path);
        if(length>best) {best=length;selected=i;}
    }
    return selected;
}
/* Public OPEN invalidates namespace DPB cluster metadata before file lookup,
 * including a later failure. This does not change the visible cwd string. */
static inline unsigned assign_join_open_slot(const struct assign_drive_table *table,
    const struct drive_state *drives,const char *name,const char *current)
{
    unsigned logical=assign_input_logical(drives,name),slot=assign_drive_slot(drives,logical);
    char relative[PATH_INPUT_BYTES];
    if(slot>=4 || table->entry[slot].active || !assign_join_namespace(table,slot)) return 4;
    if(path_normalize(current,name,logical,relative,0)) return 4;
    return assign_join_match(table,slot,relative)<26 ? slot : 4;
}
/* Return 1 when this namespace requires normalized absolute routing, 0 when
 * ordinary/drive-alias routing applies. `relative` remains the visible path. */
static int assign_join_translate(const struct assign_drive_table *table,
    const struct drive_state *drives,const char *input,const char *current,
    char translated[PATH_INPUT_BYTES],char relative[PATH_INPUT_BYTES],
    int directory,unsigned *unit)
{
    unsigned logical=assign_input_logical(drives,input),slot=assign_drive_slot(drives,logical),i,selected,n=3,real;
    const char *suffix;
    int status;
    if(logical>=26) return 0;
    if(table->entry[slot].active==2) return -15;
    if(!assign_join_namespace(table,slot)) return 0;
    status=path_normalize(current,input,logical,relative,directory);
    if(status) return status;
    selected=assign_join_match(table,slot,relative);
    if(selected<26) {
        unsigned length=assign_join_prefix(table->entry[selected].root,relative);
        *unit=table->entry[selected].unit;suffix=relative+length;
        if(*suffix=='\\') ++suffix;
        /* Selected public nonroot JOIN lookups retain origin-slot checks,
         * while ordinary paths and drive-record metadata follow exchanges. */
        if(*suffix && (logical>=4 || table->entry[logical].active==2)) return -15;
    } else {
        /* Aliases with mounted subtrees need their own physical prefix. */
        if(table->entry[slot].active==1)
            return assign_drive_translate(table,drives,input,translated,relative,directory);
        *unit=drives->physical[logical];suffix=relative;
    }
    real=drive_logical(drives,*unit);
    if(real>=26) return -15;
    translated[0]=(char)('A'+real);translated[1]=':';translated[2]='\\';
    for(i=0;suffix[i];++i) {
        if(n>=PATH_INPUT_BYTES-1) return -3;
        translated[n++]=suffix[i];
    }
    translated[n]=0;return 1;
}
#endif
