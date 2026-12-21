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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
