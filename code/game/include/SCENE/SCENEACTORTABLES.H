#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCENE_SCENEACTORTABLES_H
#define SCENE_SCENEACTORTABLES_H
#include "SCENE/SCENEPRIMARYACTORS.H"

typedef struct Shared_SceneActorTables Shared_SceneActorTables;
struct Shared_SceneActorTables {
    void *kind64e[10];
#line 8
    Shared_ScenePrimaryActors primary; /* +0x28: src/Scene_LoadLevelResources_SceneResourceState.c */
    void *kindBd6;
#line 10
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
