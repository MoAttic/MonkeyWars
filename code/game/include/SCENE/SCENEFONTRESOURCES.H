#ifndef SCENE_SCENEFONTRESOURCES_H
#define SCENE_SCENEFONTRESOURCES_H
#include "TYPES.H"

typedef struct Shared_SceneFontResources Shared_SceneFontResources;
struct Shared_SceneFontResources {
    u8 bytes[712]; /* +0x0: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char Shared_SceneFontResources_size_check[(sizeof(Shared_SceneFontResources) == 0x2C8) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEFONTRESOURCES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEFONTRESOURCES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
