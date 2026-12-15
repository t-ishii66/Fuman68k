#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/task_memory.h"

#define BASE 0x1000U
#define SIZE 4096U
static unsigned char first[SIZE+32],second[SIZE+32],before[SIZE+32];
static unsigned read32(const unsigned char *p)
{return ((unsigned)p[0]<<24)|((unsigned)p[1]<<16)|((unsigned)p[2]<<8)|p[3];}
static void write32(unsigned char *p,unsigned value)
{p[0]=value>>24;p[1]=value>>16;p[2]=value>>8;p[3]=value;}
static void reset(void)
{
    task_memory_reset();memset(first,0xa5,sizeof first);memset(second,0x5a,sizeof second);
}
static void guards(void)
{
    unsigned i;
    for(i=0;i<16;++i){assert(first[i]==0xa5&&first[SIZE+16+i]==0xa5);
        assert(second[i]==0x5a&&second[SIZE+16+i]==0x5a);}
}
static void layout_and_failures(void)
{
    struct task_memory_view view;
    reset();memcpy(before,first,sizeof first);
    assert(task_memory_create(0,first+16,BASE,SIZE,0,7)==(unsigned)-1);
    assert(task_memory_create(TASK_MEMORY_LIMIT,first+16,BASE,SIZE,0,7)==(unsigned)-1);
    assert(task_memory_create(1,first+16,BASE,15,0,7)==(unsigned)-14);
    assert(task_memory_create(1,first+16,BASE,16,1,7)==(unsigned)-14);
    assert(task_memory_create(1,first+16,0xfffffff0U,32,0,7)==(unsigned)-14);
    assert(task_memory_create(1,first+16,BASE+1,SIZE,0,7)==(unsigned)-14);
    assert(task_memory_create(1,0,BASE,SIZE,0,7)==(unsigned)-14);
    assert(!memcmp(before,first,sizeof first));
    assert(task_memory_create(1,first+16,BASE,SIZE,123,7)==BASE+16);
    assert(!task_memory_view(1,&view)&&view.head==BASE&&view.end==BASE+SIZE);
    assert(read32(first+16)==0&&read32(first+20)==7);
    assert(read32(first+24)==BASE+16+123&&read32(first+28)==0);
    memcpy(before,first,sizeof first);
    assert(task_memory_create(1,first+16,BASE,SIZE,0,7)==(unsigned)-9);
    assert(task_memory_create(2,second+16,BASE+32,512,0,8)==(unsigned)-9);
    assert(!memcmp(before,first,sizeof first));
    for(unsigned i=0;i<sizeof second;++i)assert(second[i]==0x5a);
    assert(!task_memory_active(2));guards();
}
static void allocation_modes(void)
{
    unsigned a,b,c,probe;
    reset();assert(task_memory_create(1,first+16,BASE,1024,0,7)==BASE+16);
    memcpy(before,first,sizeof first);
    probe=task_memory_alloc(1,0,~0U,7);assert(probe==(0x81000000U|992U));
    assert(!memcmp(before,first,sizeof first));
    assert(task_memory_alloc(1,3,1,7)==(unsigned)-1);
    a=task_memory_alloc(1,0,64,7);b=task_memory_alloc(1,0,128,8);
    c=task_memory_alloc(1,0,256,7);assert(a<b&&b<c);
    assert(!task_memory_free(1,a,7)&&!task_memory_free(1,c,7));
    assert(task_memory_alloc(1,1,32,7)==a);
    assert(task_memory_alloc(1,2,32,7)==BASE+1024-32);
    assert(!task_memory_resize(1,b,80,8));
    memcpy(before,first,sizeof first);
    assert(task_memory_resize(1,b,~0U,8)==(0x81000000U|(BASE+1024-32-16-b)));
    assert(!memcmp(before,first,sizeof first));
    assert(task_memory_resize(1,BASE+3,1,7)==(unsigned)-9);
    assert(task_memory_free(1,BASE+3,7)==(unsigned)-9);
    assert(!task_memory_free(1,0,7));
    assert(!task_memory_resize(1,b,96,8));
    assert(!task_memory_free(1,b,8));guards();
}
static void zero_size_and_isolation(void)
{
    unsigned body,other;
    reset();assert(task_memory_create(1,first+16,BASE,32,0,7)==BASE+16);
    body=task_memory_alloc(1,0,0,7);assert(body==BASE+32);
    assert(task_memory_containing(body)==1);
    assert(task_memory_alloc(1,0,1,7)==0x82000000U);
    assert(task_memory_resize(1,body,1,7)==0x81000000U);
    assert(!task_memory_free(1,body,7));
    assert(task_memory_create(2,second+16,0x4000,SIZE,16,8)==0x4010);
    other=task_memory_alloc(2,2,100,8);assert(other>=0x4000&&other+100<=0x4000+SIZE);
    memcpy(before,first,sizeof first);
    assert(task_memory_free(1,other,8)==(unsigned)-9);
    assert(task_memory_resize(1,other,10,8)==(unsigned)-9);
    assert(!memcmp(before,first,sizeof first));
    assert(!task_memory_release_task(1)&&!task_memory_active(1)&&task_memory_active(2));
    assert(!task_memory_resize(2,other,64,8));guards();
}
static void forged_metadata(void)
{
    unsigned offsets[]={0,8,12},values[]={BASE,BASE+15,BASE+SIZE+16};
    for(unsigned i=0;i<3;++i){
        struct task_memory_view view;
        reset();assert(task_memory_create(1,first+16,BASE,SIZE,16,7)==BASE+16);
        write32(first+16+offsets[i],values[i]);memcpy(before,first,sizeof first);
        assert(task_memory_alloc(1,0,1,7)==(unsigned)-7);
        assert(task_memory_free(1,BASE+16,7)==(unsigned)-7);
        assert(task_memory_resize(1,BASE+16,1,7)==(unsigned)-7);
        assert(task_memory_view(1,&view)==-7);
        assert(task_memory_release_task(1)==-7);
        assert(!memcmp(before,first,sizeof first));guards();
    }
}
static void process_lifetime(void)
{
    unsigned frame,process,extra,effective,end;
    reset();assert(task_memory_create(1,first+16,BASE,SIZE,0,7)==BASE+16);
    frame=task_memory_alloc(1,0,1200,7);
    assert(!task_memory_split(1,frame,64,&process)&&process==frame+64);
    assert(task_memory_parent(1,process)==7);
    end=task_memory_block_end(1,process);assert(end==frame+1200);
    extra=task_memory_alloc(1,0,32,process);
    assert(!task_memory_prepare_keep(1,process,0,&effective)&&effective==0);
    assert(!task_memory_prepare_keep(1,process,~0U,&effective)&&effective==0);
    assert(!task_memory_finish(1,process,1,16));
    assert(task_memory_block_end(1,process)==process+272&&task_memory_parent(1,process)==0);
    assert(!task_memory_resize(1,extra,48,process));
    assert(!task_memory_finish(1,process,0,0));
    assert(!task_memory_block_end(1,process)&&task_memory_free(1,extra,process)==(unsigned)-9);
    assert(!task_memory_free(1,frame,7));guards();
}
int main(void)
{
    layout_and_failures();allocation_modes();zero_size_and_isolation();
    forged_metadata();process_lifetime();
    puts("PASS task memory: MCB layout, modes, bounds, ownership, isolation and process lifetime");
    return 0;
}
