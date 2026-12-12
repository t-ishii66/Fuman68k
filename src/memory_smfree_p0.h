/* Independent narrow S_MFREE eligibility over our own allocator metadata. */
#ifndef FUMAN_MEMORY_SMFREE_P0_H
#define FUMAN_MEMORY_SMFREE_P0_H
#include "memory_owner.h"
static inline int mm_smfree_p0_allowed(const struct memory_arena *m,
                                      mm_u32 data,mm_u32 owner)
{
 mm_u32 p,process;
 if(!data || !owner || owner>0xffffffefU || !mm_valid(m))return 0;
 process=mm_find(m,owner+16U);
 if(!process || mm_read(m,process+8)-process<256U ||
    mm_read(m,process+4)==owner)return 0; /* No resident/self-owned PSP. */
 p=mm_find(m,data);
 return p && p!=m->base && p!=owner && mm_read(m,p+4)==owner;
}
#endif
