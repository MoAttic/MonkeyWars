#ifndef RENDER_EFFECT_SPAWN_VIEWS_H
#define RENDER_EFFECT_SPAWN_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
struct TripleEventsFireWithinHeightRange {
    s32 x;
    f32 y;
    s32 z;
};
struct CameraEventsSpawnAttachedEffect {
    char pad0[0xE4];
    CVector3 position;
    CVector3 offset;
};
/* The animation pool record an attached effect spawns into: not an actor, not a player. */
struct EffectEventsSpawnAttachedEffect {
    char pad0[0x6C];
    f32 scale;
    char pad70[0x1D8 - 0x70];
    void *target;
    char pad1E0[0x2A0 - 0x1E0];
    CVector3 offset;
    char pad2AC[0x11E8 - 0x2AC];
    void *child;
};
typedef struct EffectEventsSpawnAttachedEffect EffectEventsSpawnAttachedEffect;
struct EffectSpawnSourceView {
    unsigned char active;
    char pad1[7];
    CVector3 position;
    s32 id;
    char pad18[4];
    CVector3 velocity;
};
struct Spawn {
    CVector3 position;
    s32 kind;
    f32 size;
};
struct EffectSpawnModeView {
    char pad0[0x1];
    s8 team;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
