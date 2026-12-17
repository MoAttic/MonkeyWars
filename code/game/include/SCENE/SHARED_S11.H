#ifndef SCENE_SHARED_S11_H
#define SCENE_SHARED_S11_H
#include "TYPES.H"

typedef struct Shared_SceneLoadLevelResources Shared_SceneLoadLevelResources;
struct Shared_SceneLoadLevelResources {
    char pad0[0x4];
    s32 reservedWord; /* +0x4: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char Shared_SceneLoadLevelResources_size_check[(sizeof(Shared_SceneLoadLevelResources) == 0x8) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHARED_S11_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHARED_S11_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
