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
/* The floor surface record of the level pack (surface pack section), the Shared_Surface layout: 98 bytes. */
_Static_assert(sizeof(struct HorizontalMovementSurfaceView) == 98, "horizontal movement surface record");
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ACCESS_S8_10F.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
void GameObject_ApplyMaterialCurrents(LevelActor *actor, HorizontalMovementSurfaceView *material, CVector3 *movement, s32 applyDirectionalCurrent, f32 frameStep);
void GameObject_MoveToXZKeepHeight(Shared_ParticleInstance *actor, f32 x, f32 z);
#endif
