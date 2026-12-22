#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_LEGACY_COLLISION_ACTOR_H
#define COMMON_LEGACY_COLLISION_ACTOR_H
#include "TYPES.H"

typedef struct Shared_CollisionProbeState Shared_CollisionProbeState;
struct Shared_CollisionProbeState {
    u32 flags; /* +0x0: src/Unicol_MoveActorWithCollision_CollisionSweepViews.c */
    s32 w1; /* +0x4: src/Unicol_MoveActorWithCollision_CollisionSweepViews.c */
    s32 w2; /* +0x8: src/Unicol_MoveActorWithCollision_CollisionSweepViews.c */
    s32 w3; /* +0xC: src/Unicol_MoveActorWithCollision_CollisionSweepViews.c */
    s32 w4; /* +0x10: src/Unicol_MoveActorWithCollision_CollisionSweepViews.c */
    s32 w5; /* +0x14: src/Unicol_MoveActorWithCollision_CollisionSweepViews.c */
    s32 w6; /* +0x18: src/Unicol_MoveActorWithCollision_CollisionSweepViews.c */
};



typedef struct Shared_CollisionSurface Shared_CollisionSurface;
struct Shared_CollisionSurface {
    u16 id; /* +0x0: src/Unicol_MoveActorWithCollision_CollisionSweepViews.c */
    u16 flags; /* +0x2: src/Unicol_MoveActorWithCollision_CollisionSweepViews.c */
};



typedef Shared_CollisionProbeState CollisionProbeState;
typedef Shared_CollisionSurface UnicolSurfaceRecord;
#if defined(__has_include)
#endif
#endif
