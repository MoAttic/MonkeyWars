#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_WORLDRECAT1B6A4_H
#define COMMON_WORLDRECAT1B6A4_H
struct LevelBitRecord;
#ifndef WORLD_SCENE_LIST_AND_LOOKUP_DECLARATIONS_H
#define WORLD_SCENE_LIST_AND_LOOKUP_DECLARATIONS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"




extern void Scene_ClearActorLinksById(void *scene, s32 linkId);




struct ObjectSceneRegisterActorInSceneLists;
typedef struct ObjectSceneRegisterActorInSceneLists ObjectSceneRegisterActorInSceneLists;

struct SceneActorLinkGroupView;
struct SceneActorLinkGroupView {
    char pad[0xC50];
    void *actors[128];
#line 27
    int count;
};

struct SceneActorLinkGroupView;
typedef struct SceneActorLinkGroupView SceneActorLinkGroupView;

extern ActorLinkedControllerView *Scene_ResolveActorLinkGroup(SceneActorLinkGroupView *obj, int id);


struct ScenePlayerObjectListView;
struct ScenePlayerObjectListView {
    char pad0[0x1B664];
    void *objects[16];
#line 40
    s32 count;
};

struct SceneTriggerCounterOwnerView;
typedef struct SceneTriggerCounterOwnerView SceneTriggerCounterOwnerView;

extern s32 Scene_TestLevelRecordStateBit(void *world, struct LevelBitRecord *levelBitRecord);


struct World;

struct SceneCounterPairView;
typedef struct SceneCounterPairView SceneCounterPairView;




extern int g_vertexLightingMode;






struct SceneTypeFourteenActorListView;
typedef struct SceneTypeFourteenActorListView SceneTypeFourteenActorListView;

struct SceneNearestActorView;
typedef struct SceneNearestActorView SceneNearestActorView;

struct SceneNearestActorView;
struct SceneNearestActorView {
    u8 pad0[0x8];
    f32 x;
    f32 y;
    f32 z;
    u8 pad14[0x4];
    void *kind;
#line 78
    u8 pad1C[0xC8];
    u16 team;
    u8 padE6[0x8E];
    s32 active;
    u8 pad178[0x2C];
    s8 state; /* 0x1A4 */
    u8 pad1A5[0x2E8 - 0x1A5];
};

struct WorldSceneFindNearestMatchingActor;
typedef struct WorldSceneFindNearestMatchingActor WorldSceneFindNearestMatchingActor;

struct SceneNearestActorView;
struct WorldSceneFindNearestMatchingActor;
struct WorldSceneFindNearestMatchingActor {
    u8 pad0[0x138];
    void *objects;
#line 95
    u8 pad13C[0x4];
    s32 count;
};

extern SceneNearestActorView *Scene_FindNearestMatchingActor(WorldSceneFindNearestMatchingActor *world, SceneNearestActorView *self, s32 team, s32 kind, s32 activeOnly);

struct SceneDefinitionActorView;
struct SceneDefinitionActorView {
    char pad[0x18];
    void *def;
#line 105
};

struct SceneDefinitionActorView;
typedef struct SceneDefinitionActorView SceneDefinitionActorView;

struct SceneTypeFourteenActorListView;
struct SceneTypeFourteenActorListView {
    char pad[0x1B664];
    void *list[16];
#line 114
    s32 count;
};

extern SceneDefinitionActorView *Scene_FindTypeFourteenActorByDefinitionId(SceneTypeFourteenActorListView *world, s32 id);

struct SceneCounterPairView;
struct SceneCounterPairView {
    unsigned char padding_0[32];
    s32 packBankOffset;
    unsigned char padding_24[44];
    s32 packDirectory;
};




struct ScenePositionEntry;
struct ScenePositionEntry {
    char pad[8];
    f32 x;
    f32 y;
    f32 z;
};

struct ScenePositionEntry;
struct SceneListedEntryOwnerView;
struct SceneListedEntryOwnerView {
    char pad[0x1024];
    void *entries[32];
#line 143
    s32 count;
};

struct ScenePositionEntry;
struct SceneListedEntryOwnerView;
extern struct ScenePositionEntry *Scene_FindNearestListedEntry(struct SceneListedEntryOwnerView *owner, struct ScenePositionEntry *pos);




struct World;

extern SceneDefinitionActorView *Scene_FindSwitchByDefinitionId(World *world, s32 id);



struct ObjectSceneRegisterActorInSceneLists;
struct MemoryUsageStats;
struct ObjectSceneRegisterActorInSceneLists {
    char pad0[0x18];
    void *descriptor;
#line 164
    char pad1C[0xE4 - 0x1C];
    u16 model;
    char padE6[0x100 - 0xE6];
    s32 flags;
    char pad104[0x23C - 0x104];
    s32 actionReady; /* 0x23C: the latch word; its byte at +2 (bits 15..8) holds the actor's kind-1 slot */
};



struct SceneActorCategoryListsView;
struct SceneActorCategoryListsView {
    char pad0[0x144];
    void *listA[512];
#line 178
    s32 countA;
    void *listB[128];
#line 180
    s32 countB;
    char padB4C[0xC50 - 0xB4C];
    void *all[128];
#line 183
    s32 countAll;
    void *type1[64];
#line 185
    s32 countType1;
    s32 padF58;
    void *flagged[32];
#line 188
    s32 countFlagged;
    void *type5[16];
#line 190
    s32 countType5;
    void *model64F[32];
#line 192
    s32 count64F;
    void *model64D[4];
#line 194
    s32 count64D;
};




struct SceneTriggerCounterOwnerView;
struct SceneTriggerCounterOwnerView {
    u8 pad0[0x80];
    void *resource;
#line 204
    u8 pad84[0x2C];
    void *list;
#line 206
};

extern s32 Scene_GetTriggerCounterById(SceneTriggerCounterOwnerView *counterOwner, s32 counterId);


struct SceneActorCategoryListsView;
typedef struct SceneActorCategoryListsView SceneActorCategoryListsView;





struct ScenePlayerObjectListView;
typedef struct ScenePlayerObjectListView ScenePlayerObjectListView;

extern Player *Scene_FindNearestObjectToFirstPlayer(ScenePlayerObjectListView *world);












/* Shared object layout established by level-bits consumers. */
struct LevelBitRecord {
    u8 padding000[0x19E];
    u16 bitIndex; /* 0x19E */
};

#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
