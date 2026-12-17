#ifndef SCENE_SHAREDRECAT98_H
#define SCENE_SHAREDRECAT98_H
#include "TYPES.H"

typedef struct SceneSpecialActorModeView SceneSpecialActorModeView;
struct SceneSpecialActorModeView {
    char pad0[0x98];
    s32 statusBarsEnabled; /* +0x98: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char SceneSpecialActorModeSizeCheck[(sizeof(SceneSpecialActorModeView) == 0x9C) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT98_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT98_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
