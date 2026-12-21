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
extern void *g_gamePlayerAndMenuState;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
