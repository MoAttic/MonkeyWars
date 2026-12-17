#ifndef SCENE_SHAREDRECAT10V2_H
#define SCENE_SHAREDRECAT10V2_H
#include "TYPES.H"

typedef struct SceneResourceFlagsView SceneResourceFlagsView;
struct SceneResourceFlagsView {
    char pad0[0x10];
    u8 flags; /* +0x10: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char SceneResourceFlagsSizeCheck[(sizeof(SceneResourceFlagsView) == 0x11) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT10V2_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT10V2_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
