#ifndef SCENE_SHAREDRECAT94_H
#define SCENE_SHAREDRECAT94_H
#include "TYPES.H"

typedef struct SceneStatusBarModeView SceneStatusBarModeView;
struct SceneStatusBarModeView {
    char pad0[0x84];
    u8 address84; /* +0x84: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad85[0xF];
    u8 statusBarMode; /* +0x94: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char SceneStatusBarModeSizeCheck[(sizeof(SceneStatusBarModeView) == 0x95) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT94_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT94_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
