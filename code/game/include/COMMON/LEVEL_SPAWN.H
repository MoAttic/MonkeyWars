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
/* LevelPlacedActorRecord is 4 id + 12 vec4 + 12 vec10 + 4 u16 pairs (8) + 2 amount + 1 flags + 1 owner = 40.
 * LevelNode is 4 size + 4 count + one 40 byte record = 48. */
_Static_assert(sizeof(LevelPlacedActorRecord) == 40, "placed actor record");
_Static_assert(sizeof(LevelNode) == 48, "level node record");
#if defined(__has_include)
#endif
#endif
