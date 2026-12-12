/* Independent logical drive aliases. Physical file identities are separate. */
#ifndef FUMAN_ASSIGN_DRIVE_CORE_H
#define FUMAN_ASSIGN_DRIVE_CORE_H
#include "assign_query.h"
#include "drive_state.h"
#include "path_core.h"
struct assign_drive_entry {
    unsigned active,unit,source;
    char root[PATH_INPUT_BYTES],current[PATH_CURRENT_BYTES];
    char physical[PATH_INPUT_BYTES];
};
struct assign_drive_table { struct assign_drive_entry entry[26]; };
typedef char assign_drive_entry_layout[(sizeof(struct assign_drive_entry)==588) ? 1 : -1];
static unsigned assign_input_logical(const struct drive_state *drives,const char *name)
{
    unsigned c=(unsigned char)name[0];
    if(c && name[1]==':') {
        if(c>='a' && c<='z') c-=32;
        return c>='A' && c<='Z' ? c-'A' : 26;
    }
    return drives->current;
}
static unsigned assign_number_logical(const struct drive_state *drives,unsigned requested)
{ return !requested ? drives->current : requested<=26 ? requested-1 : 26; }
/* Visible letters select stable records through the DRVXCHG permutation. */
static inline unsigned assign_drive_slot(const struct drive_state *drives,unsigned logical)
{ return logical<26 ? drives->physical[logical] : 26; }
static unsigned assign_requested_path(const struct assign_drive_table *table,
    const struct drive_state *drives,const char *name)
{
    unsigned logical=assign_input_logical(drives,name),slot=assign_drive_slot(drives,logical);
    if(slot<26 && table->entry[slot].active==2) return 26;
    return slot<26 && table->entry[slot].active ? table->entry[slot].unit :
        drive_requested(drives,name);
}
static unsigned assign_requested_number(const struct assign_drive_table *table,
    const struct drive_state *drives,unsigned requested)
{
    unsigned logical=assign_number_logical(drives,requested),slot=assign_drive_slot(drives,logical);
    if(slot<26 && table->entry[slot].active==2) return 27;
    return slot<26 && table->entry[slot].active ? table->entry[slot].unit+1 :
        drive_request_number(drives,requested);
}
static int assign_drive_install(struct assign_drive_table *table,unsigned logical,
    unsigned current,unsigned unit,unsigned source,const char *root)
{
    unsigned n=0,i;
    struct assign_drive_entry *entry;
    if(logical>=26 || logical==current || table->entry[logical].active) return -14;
    if(unit>=4 || source>=26) return -15;
    while(n<PATH_INPUT_BYTES-3 && root[n]) ++n;
    if(n>=PATH_INPUT_BYTES-3) return -13;
    entry=&table->entry[logical];
    for(i=0;i<=n;++i) entry->root[i]=entry->physical[i]=root[i];
    entry->current[0]=0;entry->unit=unit;entry->source=source;entry->active=1;
    return 0;
}
/* Public mode9 resets this namespace; the physical drive cwd is independent. */
static int assign_drive_reset_current(struct assign_drive_entry *entry,unsigned command,int busy)
{
    unsigned i;
    if(command!=9 && command!=10) return -1;
    if(entry->active!=1 || entry->unit>=4) return -15;
    if(command==9) {
        if(busy) return -34;
        entry->current[0]=0;
        for(i=0;i<PATH_INPUT_BYTES;++i) {
            entry->physical[i]=entry->root[i];
            if(!entry->root[i]) break;
        }
    }
    return 0;
}
static int assign_drive_cancel(struct assign_drive_table *table,unsigned logical,unsigned current)
{
    struct assign_drive_entry *entry;
    if(logical>=26 || logical==current || !table->entry[logical].active) return -14;
    entry=&table->entry[logical];entry->active=0;entry->root[0]=entry->current[0]=entry->physical[0]=0;
    entry->unit=entry->source=0;return 0;
}
static int assign_drive_query(const struct assign_drive_entry *entry,char *out)
{
    unsigned n=0,i;
    if(!out) return -14;
    while(n<PATH_INPUT_BYTES-3 && entry->root[n]) ++n;
    if(n>=PATH_INPUT_BYTES-3) return -13;
    out[0]=(char)('A'+entry->source);out[1]=':';out[2]='\\';
    for(i=0;i<=n;++i) out[i+3]=entry->root[i];
    return entry->active==2 ? 0x60 : 0x50;
}
/* A drive alias follows physical identity when DRVXCHG changes its letter. */
static int assign_drive_query_mapped(const struct assign_drive_entry *entry,
    const struct drive_state *drives,char *out)
{
    int result=assign_drive_query(entry,out);
    if(result==0x50 || result==0x60)
        out[0]=(char)('A'+drive_logical(drives,result==0x50 ? entry->unit : entry->source));
    return result;
}
/* Return 1 for an alias, 0 for an ordinary path, negative on syntax/length.
 * Normalize before adding the physical prefix so '..' cannot escape it. */
static int assign_drive_translate(const struct assign_drive_table *table,
    const struct drive_state *drives,const char *input,char translated[PATH_INPUT_BYTES],
    char relative[PATH_INPUT_BYTES],int directory)
{
    unsigned logical=assign_input_logical(drives,input),slot=assign_drive_slot(drives,logical),i,n=3,real,prefix;
    const char *base,*suffix;
    const struct assign_drive_entry *entry;
    int status;
    if(slot>=26 || !table->entry[slot].active) return 0;
    if(table->entry[slot].active==2) return -15;
    entry=&table->entry[slot];
    status=path_normalize(entry->current,input,logical,relative,directory);
    if(status) return status;
    real=drive_logical(drives,entry->unit);
    if(real>=26) return -15;
    /* A nonroot logical cwd identifies the cached physical directory.
     * Canonical requests within that prefix use its identity even if an
     * ancestor was renamed. Other requests re-resolve the fixed alias root. */
    prefix=path_prefix_bytes(entry->current,relative);
    base=prefix ? entry->physical : entry->root;
    suffix=relative+prefix;
    if(prefix && *suffix=='\\') ++suffix;
    translated[0]=(char)('A'+real);translated[1]=':';translated[2]='\\';
    for(i=0;base[i];++i) {
        if(n>=PATH_INPUT_BYTES-1) return -3;
        translated[n++]=base[i];
    }
    if(i && suffix[0]) {
        if(n>=PATH_INPUT_BYTES-1) return -3;
        translated[n++]='\\';
    }
    for(i=0;suffix[i];++i) {
        if(n>=PATH_INPUT_BYTES-1) return -3;
        translated[n++]=suffix[i];
    }
    translated[n]=0;return 1;
}
#endif
