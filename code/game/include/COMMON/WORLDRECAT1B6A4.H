#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_WORLDRECAT1B6A4_H
#define COMMON_WORLDRECAT1B6A4_H
#ifndef WORLD_SCENE_LIST_AND_LOOKUP_DECLARATIONS_H
#define WORLD_SCENE_LIST_AND_LOOKUP_DECLARATIONS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"




extern void Scene_ClearActorLinksById(void *scene, s32 linkId);





extern struct LevelActor *Scene_ResolveActorLinkGroup(Shared_World *obj, int id);


struct LevelBitRecord;
extern s32 Scene_TestLevelRecordStateBit(void *world, struct LevelBitRecord *levelBitRecord);







extern int g_vertexLightingMode;







/* Deferred: the state byte at 0x1A4 has no LevelActor member yet. */

extern struct LevelActor *Scene_FindNearestMatchingActor(Shared_World *world, struct LevelActor *self, s32 team, s32 kind, s32 activeOnly);

extern struct LevelActor *Scene_FindTypeFourteenActorByDefinitionId(Shared_World *world, s32 id);





extern struct LevelActor *Scene_FindNearestListedEntry(Shared_World *owner, struct LevelActor *pos);








struct MemoryUsageStats;





struct SharedPlayer;
extern struct SharedPlayer *Scene_FindNearestObjectToFirstPlayer(Shared_World *world);

/* Shared object layout established by level-bits consumers. */
struct LevelBitRecord {
    u8 padding000[0x19E];
    u16 bitIndex; /* 0x19E */
};

#endif
#if defined(__has_include)
#endif
#endif
