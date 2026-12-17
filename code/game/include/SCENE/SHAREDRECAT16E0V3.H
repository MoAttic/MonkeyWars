#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SCENE_SHAREDRECAT16E0V3_H
#define SCENE_SHAREDRECAT16E0V3_H
#include "TYPES.H"

typedef struct ScenePlayerNavigationLinkView ScenePlayerNavigationLinkView;
struct ScenePlayerNavigationLinkView {
    char pad0[0x8];
    u8 address8; /* +0x8: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad9[0x144B];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr navigationRecord;
#else
#line 10
    void * navigationRecord; /* +0x1454: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 11
    char pad1458[0x288];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr nextPlayer;
#else
#line 12
    void * nextPlayer; /* +0x16E0: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 13
};
typedef char ScenePlayerNavigationLinkSizeCheck[GUEST_LAYOUT(sizeof(ScenePlayerNavigationLinkView) == 0x16E4) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT16E0V3_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT16E0V3_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
