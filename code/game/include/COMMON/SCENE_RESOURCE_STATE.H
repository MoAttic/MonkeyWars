#ifndef COMMON_SCENE_RESOURCE_STATE_H
#define COMMON_SCENE_RESOURCE_STATE_H
#include "TYPES.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"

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
struct EffectSystem {
    Shared_Particle effects[128];
    IntrusiveList free;
    IntrusiveList groups;
    IntrusiveList lists[3];
    void *resource;
    void *last;
};
typedef struct EffectSystem EffectSystem;
typedef struct EffectSystem SlotPool;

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
