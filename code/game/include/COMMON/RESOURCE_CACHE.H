#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_RESOURCE_CACHE_H
#define COMMON_RESOURCE_CACHE_H
#include "COMMON/MANAGER.H"
#include "TYPES.H"
struct ResLink {
    s32 reservedWord0;
    s32 reservedWord4;
    s32 reservedWord8;
    s32 reservedWordC;
    s32 owner;
    s32 reservedWord14;
    s32 reservedWord18;
    s32 reservedWord1C;
    s32 reservedWord20;
    void *nextLink;
    void *prevLink;
};
/* The node and request pools and the frame slot that is being built. Each word has one home: the lists of both pools
   with their counts are the globals of SYSTEM/LIST.H, and the frame stamp is the count of g_resourceActivityState. */
struct ResMgr {
    void *nodes;
    void *links;
    s32 slotProtected[2];
    s32 selectedSlot; /* -1 between two frames */
};
extern struct ResMgr g_resourceCacheManager;
#if defined(__has_include)
#endif
#endif
