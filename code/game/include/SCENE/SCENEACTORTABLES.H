#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SCENE_SCENEACTORTABLES_H
#define SCENE_SCENEACTORTABLES_H
#include "SCENE/SCENEPRIMARYACTORS.H"

typedef struct Shared_SceneActorTables Shared_SceneActorTables;
struct Shared_SceneActorTables {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr kind64e[10];
#else
#line 7
    void * kind64e[10]; /* +0x0: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 8
    Shared_ScenePrimaryActors primary; /* +0x28: src/Scene_LoadLevelResources_SceneResourceState.c */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr kindBd6;
#else
#line 9
    void * kindBd6; /* +0x3C: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 10
};
typedef char Shared_SceneActorTables_size_check[GUEST_LAYOUT(sizeof(Shared_SceneActorTables) == 0x40) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEACTORTABLES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEACTORTABLES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
