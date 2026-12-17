#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef WORLD_SCENE_UNPACKIMAGESWITHHIGHBOOST_H
#define WORLD_SCENE_UNPACKIMAGESWITHHIGHBOOST_H
#include "TYPES.H"
struct NearbySpecialActorView {
    u8 kind;
    char pad1[0x17];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr definition;
#else
#line 7
    s32 *definition;
#endif
#line 8
    char pad2[0xE4 - 0x1C];
    u16 modelId;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_WORLD_SCENE_UNPACKIMAGESWITHHIGHBOOST_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_WORLD_SCENE_UNPACKIMAGESWITHHIGHBOOST_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
