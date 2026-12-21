#include "PORT/PTR_OPS.H"
#line 1
#ifndef WORLD_SCENE_UNPACKIMAGESWITHHIGHBOOST_H
#define WORLD_SCENE_UNPACKIMAGESWITHHIGHBOOST_H
#include "TYPES.H"
struct NearbySpecialActorView {
    u8 kind;
    char pad1[0x17];
    void *definition;
#line 8
    char pad2[0xE4 - 0x1C];
    u16 modelId;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
