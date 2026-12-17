#ifndef SCENE_SIMPLE_INSTANCE_RECORD_H
#define SCENE_SIMPLE_INSTANCE_RECORD_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
typedef struct CROMSimpleInstance {
    s32 visBits;
    CVector3 position;
    f32 maxRadius;
    u16 type;
    u16 region;
    u16 flags;
    u16 id;
    u16 variation;
    s8 rotY;
    u8 pad;
} CROMSimpleInstance;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SIMPLE_INSTANCE_RECORD_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SIMPLE_INSTANCE_RECORD_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
