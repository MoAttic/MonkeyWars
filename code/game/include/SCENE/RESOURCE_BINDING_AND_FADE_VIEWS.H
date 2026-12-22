#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCENE_RESOURCE_BINDING_AND_FADE_VIEWS_H
#define SCENE_RESOURCE_BINDING_AND_FADE_VIEWS_H
#include "TYPES.H"
#include "COMMON/MANAGER.H"
#include "COMMON/ITEMRECAT20V1.H"
struct Manager {
    OSMesgQueue requests;
    OSMesg requestMessages[64];
    u8 requestStorage[2348 - sizeof(OSMesgQueue) - 64 * sizeof(OSMesg)];
    IntrusiveList pending;
    IntrusiveList active;
    char padActive[0x20 - sizeof(IntrusiveList)];
    char lock[24];
    char reservedBytes[0x24];
    s32 mask;
};
struct GeometryVariantByteView {
    unsigned char padding_0[18];
    signed char propModelIndex;
};


struct CacheAllocationNodeView {
    int payload;
    int reservedWord;
    int reservedWord1;
    int reservedWord2;
};

/* Actor resource fade selects the near/far value using its frame threshold. */
struct ResourceFadeDefinition {
    u8 reserved0[0xE];
    s8 nearValue; /* 0xE */
    s8 farValue; /* 0xF */
    u8 reserved10[0x14];
    u32 threshold; /* 0x24 */
};
struct ResourceNodePair {
    void *first;
#line 68
    void *second;
#line 69
};
/* Resource manager slot and its wait queue (g_resourceSlotLockState / g_resourceHeapLockQueue). */
typedef struct ResourceLockState {
    s32 slot;
    u8 reserved4[0xB98 - 4];
    OSMesgQueue waitQueue;
} ResourceLockState;
extern int Statinst_SelectDistanceVariant(void *object);
extern void Statinst_RefreshResourceUsage(void *resourceBinding);
extern s8 Statinst_SelectGameModeVariant(struct LevelActor *actor);
extern void Statinst_DrawForGameMode(void *);
extern CachedResource *Cache_RequestPairedResource(s32 unused, s32 key, CachedResource *first, CachedResource *second, s32 mode, void *owner, void *tag, void *spare, s32 async);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
