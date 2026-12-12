#include "disk_media.h"
#include "block.h"
struct disk_media_state disk_media_state;
static unsigned char fs_snapshot[DISK_MEDIA_UNITS];
static struct disk_media_read_scope read_scope;
static unsigned read_failure;
static unsigned next(unsigned value) {++value;return value ? value : 1;}
void disk_media_initialize(unsigned boot)
{
    unsigned i;
    read_scope.active=0;read_failure=1;
    for(i=0;i<DISK_MEDIA_UNITS;++i) {
        struct disk_media_unit *u=&disk_media_state.unit[i];
        fs_snapshot[i]=0;
        u->known=u->lost=u->epoch=u->search_run=u->search_epoch=u->search_token=0;
    }
    disk_media_state.serial=1;disk_media_state.boot=boot;
}
unsigned disk_media_known(unsigned unit)
{ return unit<DISK_MEDIA_UNITS && disk_media_state.unit[unit].known; }
unsigned disk_media_lost(unsigned unit)
{ return unit<DISK_MEDIA_UNITS && disk_media_state.unit[unit].lost; }
unsigned disk_media_epoch(unsigned unit)
{ return unit<DISK_MEDIA_UNITS ? disk_media_state.unit[unit].epoch : 0; }
void disk_media_removed(unsigned unit)
{
    struct disk_media_unit *u;
    if(unit>=DISK_MEDIA_UNITS) return;
    u=&disk_media_state.unit[unit];
    if(u->known && !u->lost) {u->lost=1;u->epoch=next(u->epoch);}
}
int disk_media_check(unsigned unit)
{
    struct disk_media_unit *u;
    int history,present;
    if(unit>=DISK_MEDIA_UNITS) return -15;
    u=&disk_media_state.unit[unit];
    if(!u->known || u->lost) return -13;
    history=disk_drive_status(unit,8);present=disk_drive_status(unit,9);
    if(history!=1 || present<0 || !(present&2) || (present&1)) {
        u->lost=1;u->epoch=next(u->epoch);return -13;
    }
    return 0;
}
int disk_media_claim(unsigned unit)
{
    struct disk_media_unit *u;
    int history,present;
    if(unit>=DISK_MEDIA_UNITS) return -15;
    u=&disk_media_state.unit[unit];
    if(u->known && !u->lost) return disk_media_check(unit);
    present=disk_drive_status(unit,9);history=disk_drive_status(unit,8);
    if(present<0 || !(present&2) || (present&1) || (history!=1 && history!=255)) return -13;
    u->known=1;u->lost=0;u->epoch=next(u->epoch);fs_snapshot[unit]=0;return 0;
}
int disk_media_boot_check(void)
{ return disk_media_check(disk_media_state.boot); }
unsigned disk_media_search_token(unsigned unit,unsigned run)
{
    struct disk_media_unit *u;
    if(!disk_media_known(unit) || disk_media_lost(unit) || disk_media_fs_flags(unit)) return 0;
    u=&disk_media_state.unit[unit];
    if(!u->search_token || u->search_run!=run || u->search_epoch!=u->epoch) {
        disk_media_state.serial=next(disk_media_state.serial);
        u->search_token=disk_media_state.serial;u->search_run=run;u->search_epoch=u->epoch;
    }
    return u->search_token;
}

unsigned disk_media_fs_flags(unsigned unit)
{ return unit<DISK_MEDIA_UNITS ? fs_snapshot[unit] : 3U; }
void disk_media_fs_invalidate(unsigned unit,unsigned uncertain)
{
    if(unit<DISK_MEDIA_UNITS) {
        fs_snapshot[unit]|=(unsigned char)(uncertain ? 3U : 1U);
        disk_media_state.unit[unit].search_token=0;
    }
}
int disk_media_fs_accept(unsigned unit)
{
    if(unit>=DISK_MEDIA_UNITS || (fs_snapshot[unit]&2U)) return -13;
    fs_snapshot[unit]=0;return 0;
}

int disk_media_claim_raw(unsigned unit)
{
    unsigned replaced=disk_media_known(unit) && disk_media_lost(unit);
    int status=disk_media_claim(unit);
    if(!status && replaced) disk_media_fs_invalidate(unit,0);
    return status;
}

static int read_scope_valid(unsigned unit,unsigned epoch)
{
    return unit<DISK_MEDIA_UNITS && disk_media_known(unit) && !disk_media_lost(unit) &&
        disk_media_epoch(unit)==epoch && !disk_media_fs_flags(unit);
}
void disk_media_read_enter(unsigned unit,struct disk_media_read_scope *saved)
{
    saved->active=read_scope.active;saved->unit=read_scope.unit;
    saved->epoch=read_scope.epoch;saved->failure=read_failure;
    read_scope.unit=unit;read_scope.epoch=disk_media_epoch(unit);
    read_scope.active=read_scope_valid(unit,read_scope.epoch);
}
void disk_media_read_leave(const struct disk_media_read_scope *saved)
{
    read_scope.active=saved->active && saved->failure==read_failure &&
        read_scope_valid(saved->unit,saved->epoch);
    read_scope.unit=saved->unit;read_scope.epoch=saved->epoch;
}
void disk_media_read_failed(unsigned unit)
{
    (void)unit;
    read_scope.active=0;read_failure=next(read_failure);
}
int disk_media_read_check(unsigned unit)
{
    int status;
    if(unit>=DISK_MEDIA_UNITS) return -15;
    if(read_scope.active && read_scope.unit==unit &&
       read_scope_valid(unit,read_scope.epoch)) return 0;
    if(read_scope.active && read_scope.unit==unit)read_scope.active=0;
    /* Outside a valid scoped cache read retain both hardware polls, including
     * observing a real exchange while a filesystem snapshot is invalid. */
    status=disk_media_check(unit);
    return status ? status : disk_media_fs_flags(unit) ? -13 : 0;
}
