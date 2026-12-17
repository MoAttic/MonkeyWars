#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_LEVEL_SPAWN_H
#define COMMON_LEVEL_SPAWN_H
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/LEVEL_PLACEMENT.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/LEVEL_INPUT.H"
typedef struct LevelNode {
    s32 size;
    s32 count;
    LevelPlacedActorRecord records[1];
} LevelNode;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gamePlayerAndMenuState;
#else
#line 14
extern GUEST_PTR_FIELD(void *) g_gamePlayerAndMenuState;
#define g_gamePlayerAndMenuState STORAGE_VIEW(g_gamePlayerAndMenuState, SharedPlayer *)
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_LEVEL_SPAWN_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_LEVEL_SPAWN_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
