#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCENE_SCENEACTORPREFIX_H
#define SCENE_SCENEACTORPREFIX_H
#include "TYPES.H"

typedef struct Shared_SceneActorPrefix Shared_SceneActorPrefix;
struct Shared_SceneActorPrefix {
    u8 pad0[24]; /* +0x0: src/Scene_LoadLevelResources_SceneResourceState.c */
    void *definition;
#line 9
    u8 pad1C[200]; /* +0x1C: src/Scene_LoadLevelResources_SceneResourceState.c */
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
