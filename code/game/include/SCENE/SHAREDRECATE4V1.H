#include "PORT/PTR_OPS.H"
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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
