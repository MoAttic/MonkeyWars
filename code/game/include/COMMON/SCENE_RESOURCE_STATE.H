#ifndef COMMON_SCENE_RESOURCE_STATE_H
#define COMMON_SCENE_RESOURCE_STATE_H
#include "TYPES.H"

struct CActiveLink {
    void *prev;
#line 63
    void *next;
#line 64
    void *object;
#line 65
    f32 remaining;
};

struct CDLight_t {
    void *m_pPrev;
#line 115
    void *m_pNext;
#line 116
    void *m_pROMLight;
#line 117
    f32 m_ColorFade;
    s16 x, y, z;
    s16 m_bEnabled;
};
struct CGameDynamicLight_t {
    IntrusiveList m_ActiveList;
    IntrusiveList m_FreeList;
    struct CDLight_t m_DLights[8];
};
typedef struct EntryBlock {
    void *entries;
    s32 half, remaining;
    u8 *next;
} EntryBlock;
typedef struct PoolSlot {
    u8 kind;
    char pad1[0x17];
    void *definition;
    char pad1C[0x5C - 0x1C];
    s32 word5C;
    char pad60[0x1DC - 0x60];
    s32 word1DC;
    char pad1E0[4];
    s32 word1E4;
    void *prev, *next, *livePrev, *liveNext;
} PoolSlot;

typedef struct SlotPool {
    PoolSlot slots[128];
    IntrusiveList freeList;
    IntrusiveList liveList;
    IntrusiveList groups[3];
    s32 owner;
    s32 count;
} SlotPool;

typedef struct SceneLevelResources {
    void *levelIndexResourceHandle, *collisionResourceHandle, *gridBoundsResourceHandle;
    void *sceneIndexResourceHandle, *levelInfoResourceHandle, *skyLayersResourceHandle;
    void *animatedInstancesResourceHandle, *actorLinksResourceHandle;
    void *matrixPoolResourceHandle, *levelPathsResourceHandle;
    void *navPointsResourceHandle, *navLinksResourceHandle, *navVisionResourceHandle;
    void *visibilityResourceHandle;
    void *visibilityTable;
    char levelNameBuffer[64];
    f32 minimumCollisionY;
    void *skyLayerEntries;
    s32 skyLayerCount;
    struct CGameDynamicLight_t dynamicLightPool;
    void *searchNodeStorage;
    s32 sceneLoadResetState;
    s32 visibilityHeader[6];
    s32 hasVisibilityPayload;
    struct { u32 words[7]; } simpleModelHeaders[5];
} SceneLevelResources;
#endif
