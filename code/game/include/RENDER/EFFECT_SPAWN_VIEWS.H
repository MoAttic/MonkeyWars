#ifndef RENDER_EFFECT_SPAWN_VIEWS_H
#define RENDER_EFFECT_SPAWN_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
struct TripleEventsFireWithinHeightRange {
    s32 x;
    f32 y;
    s32 z;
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
