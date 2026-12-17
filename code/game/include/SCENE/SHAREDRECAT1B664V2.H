#ifndef SCENE_SHAREDRECAT1B664V2_H
#define SCENE_SHAREDRECAT1B664V2_H
#include "TYPES.H"

typedef struct SceneSelectedActorSlotView SceneSelectedActorSlotView;
struct SceneSelectedActorSlotView {
    char pad0[0x1B664];
    s32 selectedActor; /* +0x1B664: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char SceneSelectedActorSlotSizeCheck[(sizeof(SceneSelectedActorSlotView) == 0x1B668) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT1B664V2_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SHAREDRECAT1B664V2_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
