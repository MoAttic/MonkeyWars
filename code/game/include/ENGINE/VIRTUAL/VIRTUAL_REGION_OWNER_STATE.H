#include "PORT/PTR_OPS.H"
#line 1
#ifndef ENGINE_VIRTUAL_VIRTUAL_REGION_OWNER_STATE_H
#define ENGINE_VIRTUAL_VIRTUAL_REGION_OWNER_STATE_H
#include "TYPES.H"
struct VirtualRegionOwnerState {
    s32 reservedWord;
    u32 handle;
    s32 queue;
};
struct RegionDesc {
    s32 pad0;
    s32 size;
    void *region;
#line 13
    void *mapping;
#line 14
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
