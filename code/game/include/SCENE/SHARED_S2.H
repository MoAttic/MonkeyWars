#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SCENE_SHARED_S2_H
#define SCENE_SHARED_S2_H
#include "TYPES.H"

typedef struct ScenePlayerResourceView ScenePlayerResourceView;
struct ScenePlayerResourceView {
    char pad0[0x5D8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr profile;
#else
#line 8
    struct ScenePlayerProfileView * profile; /* +0x5D8: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 9
    char pad5DC[0xE78];
    s32 controllerState; /* +0x1454: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char ScenePlayerResourceViewSizeCheck[GUEST_LAYOUT(sizeof(ScenePlayerResourceView) == 0x1458) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHARED_S2_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHARED_S2_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
