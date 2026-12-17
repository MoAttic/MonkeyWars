#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SCENE_SHAREDRECATE4V1_H
#define SCENE_SHAREDRECATE4V1_H
#include "SCENE/SCENEACTORKIND.H"
#include "SCENE/SCENEACTORPREFIX.H"

typedef struct SceneActorKindView SceneActorKindView;
struct SceneActorKindView {
    Shared_SceneActorPrefix prefix; /* +0x0: src/Scene_LoadLevelResources_SceneResourceState.c */
    Shared_SceneActorKind kind; /* +0xE4: src/Scene_LoadLevelResources_SceneResourceState.c */
    char padE6[0x2];
};
typedef char SceneActorKindViewSizeCheck[GUEST_LAYOUT(sizeof(SceneActorKindView) == 0xE8) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECATE4V1_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECATE4V1_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
