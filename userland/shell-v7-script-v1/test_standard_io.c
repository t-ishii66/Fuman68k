#include <assert.h>
#include <stdio.h>
#include "standard_io.h"
static int descriptors[32],position[16],fail_dup,fail_restore,dup_count,restores,closes;
static void reset(void)
{
    int i;
    for(i=0;i<32;++i) descriptors[i]=i<5 ? i+1 : 0;
    for(i=0;i<16;++i) position[i]=0;
    fail_dup=fail_restore=-1;dup_count=restores=closes=0;
}
static int duplicate(int fd)
{
    int i;
    if(dup_count++==fail_dup) return -4;
    assert(fd>=0 && fd<32 && descriptors[fd]);
    for(i=5;i<32;++i) if(!descriptors[i]) {
        descriptors[i]=descriptors[fd];return i;
    }
    return -4;
}
static int close_handle(int fd)
{
    assert(fd>=0 && fd<32 && descriptors[fd]);
    descriptors[fd]=0;++closes;return 0;
}
static int duplicate_to(int fd,int target)
{
    ++restores;
    assert(fd>=5 && fd<32 && descriptors[fd]);
    if(target==fail_restore) return -6;
    descriptors[target]=descriptors[fd];
    return 123; /* Only sign is defined for successful DUP2. */
}
int main(void)
{
    struct fsh_standard_io saved;
    int i,j;
    reset();assert(!fsh_standard_save(&saved,duplicate,close_handle));
    position[descriptors[0]]=9;
    for(i=0;i<5;++i) descriptors[i]=10; /* Child closes/rebinds all five. */
    assert(!fsh_standard_restore(&saved,duplicate_to,close_handle));
    for(i=0;i<5;++i) assert(descriptors[i]==i+1 && saved.handles[i]==-1);
    assert(position[descriptors[0]]==9 && restores==5 && closes==5);
    for(j=0;j<5;++j) {
        reset();fail_dup=j;
        assert(fsh_standard_save(&saved,duplicate,close_handle)==-4);
        for(i=0;i<32;++i) assert(descriptors[i]==(i<5 ? i+1 : 0));
        assert(closes==j);
    }
    reset();assert(!fsh_standard_save(&saved,duplicate,close_handle));
    fail_restore=2;
    assert(fsh_standard_restore(&saved,duplicate_to,close_handle)==-6);
    assert(restores==5 && closes==5);
    for(i=5;i<32;++i) assert(!descriptors[i]);
    puts("PASS standard IO reference preservation, partial failure, shared offset, restore failure");
    return 0;
}
