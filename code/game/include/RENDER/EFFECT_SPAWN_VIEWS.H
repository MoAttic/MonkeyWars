#ifndef RENDER_EFFECT_SPAWN_VIEWS_H
#define RENDER_EFFECT_SPAWN_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
struct Field_s32_2E0 {
    char pad[0x2E0];
    s32 value;
};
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_EFFECT_SPAWN_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_EFFECT_SPAWN_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
