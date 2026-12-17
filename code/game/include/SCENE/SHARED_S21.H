#ifndef SCENE_SHARED_S21_H
#define SCENE_SHARED_S21_H
#include "TYPES.H"

typedef struct SceneResourceSectionHeader SceneResourceSectionHeader;
struct SceneResourceSectionHeader {
    char pad0[0x4];
    s32 reservedWord; /* +0x4: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char SceneResourceSectionHeaderSizeCheck[(sizeof(SceneResourceSectionHeader) == 0x8) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHARED_S21_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHARED_S21_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
