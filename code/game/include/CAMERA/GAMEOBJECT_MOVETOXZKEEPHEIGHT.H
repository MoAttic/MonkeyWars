#ifndef CAMERA_GAMEOBJECT_MOVETOXZKEEPHEIGHT_H
#define CAMERA_GAMEOBJECT_MOVETOXZKEEPHEIGHT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
struct HorizontalMovementSurfaceView {
    char pad0[0x52];
    u16 flags;
    char pad54[9];
    u8 strength;
    char pad5e[1];
    s8 x;
    s8 y;
    s8 z;
};
struct ActorHorizontalMovementView {
    u8 kind;
    char pad1[0x1f];
    f32 vertical;
    char pad24[4];
    CVector3 current;
    char pad34[4];
    s32 flags;
    char pad3c[0x30];
    f32 yaw;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_CAMERA_GAMEOBJECT_MOVETOXZKEEPHEIGHT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_CAMERA_GAMEOBJECT_MOVETOXZKEEPHEIGHT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
