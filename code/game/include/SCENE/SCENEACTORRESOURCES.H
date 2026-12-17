#ifndef SCENE_SCENEACTORRESOURCES_H
#define SCENE_SCENEACTORRESOURCES_H
#include "TYPES.H"

typedef struct Shared_SceneActorResources Shared_SceneActorResources;
struct Shared_SceneActorResources {
    u8 base; /* +0x0: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char Shared_SceneActorResources_size_check[(sizeof(Shared_SceneActorResources) == 0x1) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEACTORRESOURCES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEACTORRESOURCES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
