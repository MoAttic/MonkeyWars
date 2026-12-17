#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SCENE_SHAREDRECAT1B664V1_H
#define SCENE_SHAREDRECAT1B664V1_H
typedef struct SceneLoadedResourceView SceneLoadedResourceView;
struct SceneLoadedResourceView {
    char pad0[0x1B664];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr loadedResource;
#else
#line 6
    void * loadedResource; /* +0x1B664: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 7
};
typedef char SceneLoadedResourceViewSizeCheck[GUEST_LAYOUT(sizeof(SceneLoadedResourceView) == 0x1B668) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT1B664V1_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT1B664V1_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
