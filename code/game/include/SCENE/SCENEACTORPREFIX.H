#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SCENE_SCENEACTORPREFIX_H
#define SCENE_SCENEACTORPREFIX_H
#include "TYPES.H"

typedef struct Shared_SceneActorPrefix Shared_SceneActorPrefix;
struct Shared_SceneActorPrefix {
    u8 pad0[24]; /* +0x0: src/Scene_LoadLevelResources_SceneResourceState.c */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr definition;
#else
#line 8
    void * definition; /* +0x18: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 9
    u8 pad1C[200]; /* +0x1C: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char Shared_SceneActorPrefix_size_check[GUEST_LAYOUT(sizeof(Shared_SceneActorPrefix) == 0xE4) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEACTORPREFIX_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEACTORPREFIX_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
