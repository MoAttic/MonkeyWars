#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SCENE_SHARED_S14_H
#define SCENE_SHARED_S14_H
#include "TYPES.H"

typedef struct SceneResourceSectionPointerView SceneResourceSectionPointerView;
struct SceneResourceSectionPointerView {
    char pad0[0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sectionWords;
#else
#line 8
    s32 * sectionWords; /* +0x18: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 9
};
typedef char SceneResourceSectionPointerSizeCheck[GUEST_LAYOUT(sizeof(SceneResourceSectionPointerView) == 0x1C) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHARED_S14_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHARED_S14_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
