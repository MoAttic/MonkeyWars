#ifndef COMMON_SCENE_EFFECT_POOL_H
#define COMMON_SCENE_EFFECT_POOL_H
#include "COMMON/ITEMRECAT20V1.H"

struct SkyLayerRuntimeView {
    char gap0[4];
    void *next;
#line 77
    char gap8[4];
    void *descriptor;
#line 79
    u16 mask;
    char gap12[2];
    s32 texture[2];
    f32 offsetS;
    f32 offsetT;
    char gap24[4];
    UnitVtx vertices[2][15];
    f32 throttle;
    f32 phase;
    f32 depth;
    f32 phaseScale;
    f32 textureScale;
    f32 trim;
    f32 opacity;
};

struct Scene {
    struct SkyLayerRuntimeView entries[4];
    IntrusiveList freeObjects;
    IntrusiveList active;
    u16 effectMask;
};
#endif
