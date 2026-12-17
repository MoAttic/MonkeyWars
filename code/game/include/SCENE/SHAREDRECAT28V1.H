#ifndef SCENE_SHAREDRECAT28V1_H
#define SCENE_SHAREDRECAT28V1_H
#include "TYPES.H"

typedef struct SceneActorDefinitionKindView SceneActorDefinitionKindView;
struct SceneActorDefinitionKindView {
    s32 kind; /* +0x0: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad4[0x24];
    s16 flags; /* +0x28: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad2A[0x2];
};
typedef char SceneActorDefinitionKindSizeCheck[(sizeof(SceneActorDefinitionKindView) == 0x2C) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT28V1_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT28V1_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
