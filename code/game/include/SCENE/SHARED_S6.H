#ifndef SCENE_SHARED_S6_H
#define SCENE_SHARED_S6_H
#include "TYPES.H"

typedef struct ScenePlayerProfileView ScenePlayerProfileView;
struct ScenePlayerProfileView {
    char pad0[0x80];
    s8 characterKind; /* +0x80: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char ScenePlayerProfileViewSizeCheck[(sizeof(ScenePlayerProfileView) == 0x81) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHARED_S6_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHARED_S6_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
