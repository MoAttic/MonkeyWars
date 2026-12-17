#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr region;
#else
#line 12
    struct Region *region;
#endif
#line 13
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr mapping;
#else
#line 13
    void *mapping;
#endif
#line 14
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../PORT/GUEST_CHECKS/INCLUDE_ENGINE_VIRTUAL_VIRTUAL_REGION_OWNER_STATE_H.H")
#include "../../PORT/GUEST_CHECKS/INCLUDE_ENGINE_VIRTUAL_VIRTUAL_REGION_OWNER_STATE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
