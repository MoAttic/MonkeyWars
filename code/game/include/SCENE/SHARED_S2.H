#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCENE_SHARED_S2_H
#define SCENE_SHARED_S2_H
#include "TYPES.H"

typedef struct ScenePlayerResourceView ScenePlayerResourceView;
struct ScenePlayerResourceView {
    char pad0[0x5D8];
    void *profile;
#line 9
    char pad5DC[0xE78];
    s32 controllerState; /* +0x1454: src/Scene_LoadLevelResources_SceneResourceState.c */
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
