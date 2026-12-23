#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCENE_RESOURCE_BINDING_AND_FADE_VIEWS_H
#define SCENE_RESOURCE_BINDING_AND_FADE_VIEWS_H
#include "TYPES.H"
#include "COMMON/MANAGER.H"
#include "COMMON/ITEMRECAT20V1.H"
/* Native resource request manager (g_resourceRequestManager, defined in resources.c). Only the async mask is read. */
struct Manager {
    s32 mask;
};
struct GeometryVariantByteView {
    unsigned char padding_0[18];
    signed char propModelIndex;
};
/* The prop geometry variant record of the level pack (prop geometry pack section): 19 bytes. */
_Static_assert(sizeof(struct GeometryVariantByteView) == 19, "geometry variant record");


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
_Static_assert(sizeof(struct ResourceFadeDefinition) == 40, "pack record");
struct ResourceNodePair {
    void *first;
#line 68
    void *second;
#line 69
};
extern int Statinst_SelectDistanceVariant(void *object);
extern void Statinst_RefreshResourceUsage(void *resourceBinding);
extern s8 Statinst_SelectGameModeVariant(struct LevelActor *actor);
extern void Statinst_DrawForGameMode(void *);
extern CachedResource *Cache_RequestPairedResource(s32 unused, s32 key, CachedResource *first, CachedResource *second, s32 mode, void *owner, void *tag, void *spare, s32 async);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
