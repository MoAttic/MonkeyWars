#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SCENE_SCENEPRIMARYACTORS_H
#define SCENE_SCENEPRIMARYACTORS_H
typedef struct Shared_ScenePrimaryActors Shared_ScenePrimaryActors;
struct Shared_ScenePrimaryActors {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actors[4];
#else
#line 5
    void * actors[4]; /* +0x0: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 6
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr kindBd7;
#else
#line 6
    void * kindBd7; /* +0x10: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 7
};
typedef char Shared_ScenePrimaryActors_size_check[GUEST_LAYOUT(sizeof(Shared_ScenePrimaryActors) == 0x14) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEPRIMARYACTORS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEPRIMARYACTORS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
