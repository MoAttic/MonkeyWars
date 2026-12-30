#include "TYPES.H"
#include <stddef.h>
#include "PORT/GAME_FAIL.H"
#include "COMMON/MANAGER.H"
#include "COMMON/RESOURCE_CACHE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "SCENE/CACHE_INITIALIZERESOURCECACHE.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "TYPES.H"
#include "COMMON/CACHE_ALLOCATERESOURCE.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/SESSIONHANDLERROW.H"



extern struct CacheResourceBlockView *Cache_AllocateResourceNodeStorage(s32, s32, u32);

#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"

extern struct CacheResourceBlockView *Cache_AcquireResourceNodeWithEviction(s32, u32);


extern void Cache_InsertResourceByAddress(s32 unused, void *object);

extern void Cache_ReleasePendingResourceEntry(s32 unused0, void *entryAddress);

extern void Cache_TouchResource(void *, CacheResourceNode *);

extern void Cache_ReleaseResourceCompletely(void *, void *);

extern void Cache_WaitForResourceSlotRelease(void);

extern s32 Cache_SelectAllocationCandidate(s32, s32, s32);



extern s32 g_resourceSlotActivity[];

struct CacheResourceBlockView *Cache_AllocateResource(s32 unusedCache, s32 byteCount, u32 allocationFlags, const void *context) {
    (void)unusedCache;
    (void)context;
    return Cache_AllocateResourceNodeStorage(0, byteCount, allocationFlags);
}

struct CacheResourceBlockView *Cache_AllocateResourceAt(void *address, void *requestedAddress, s32 byteCount, char *name) {
    (void)address;
    (void)name;
    struct CacheResourceBlockView *allocatedResource;
    void *allocatedAddress;

    allocatedResource = Cache_AcquireResourceNodeWithEviction(0, 0U);
    if (allocatedResource != 0) {
        allocatedAddress = Heap_AllocateAtAddress(&g_runtimeHeap, requestedAddress, byteCount);
        allocatedResource->data = allocatedAddress;
        if (allocatedAddress != NULL) {
            allocatedResource->second = byteCount;
            allocatedResource->fourth = (s32)((u32)allocatedResource->fourth | 3U);
            Cache_InsertResourceByAddress(0, allocatedResource);
        } else {
            Cache_ReleasePendingResourceEntry(0, allocatedResource);
#line 104
            allocatedResource = 0;
        }
    }
    return allocatedResource;
}

void Cache_LockResource(void *cacheContext, CacheResourceNode *resource) {
    (void)cacheContext;
    CacheResourceNode *resourceNode;

    resourceNode = resource;
    Cache_TouchResource(0, resourceNode);
    resourceNode->references += 1;
    resourceNode->flags |= 0x100U;
}

void Cache_UnlockResource(void *cacheContext, CacheResourceNode *resource) {
    (void)cacheContext;
    CacheResourceNode *resourceNode;

    resourceNode = resource;
    resourceNode->references -= 1;
    if (resourceNode->references == 0) {
        resourceNode->flags &= ~0x100U;
    }
}

void Cache_ReleaseResource(void *cacheContext, void *resource) {
    (void)cacheContext;

    Cache_ReleaseResourceCompletely(0, resource);
}

void Cache_DrainAndCompactResources(s32 unusedHeap) {
    (void)unusedHeap;

    Cache_WaitForResourceSlotRelease();
    while (Cache_SelectAllocationCandidate(0, 0, 0) != 0) {
    }
    Cache_CompactResourceHeap(0, 1);
}

/* There are two frame slots. No slot is selected between frames, where the selected slot is -1. */
static int is_slot(s32 slot) {
    return slot == 0 || slot == 1;
}

void Cache_SelectResourceSlot(s32 unused, s32 resourceSlot) {
    (void)unused;
    if (!is_slot(resourceSlot)) {
        G_Fatal("resource slot %d is not one of the two frame slots", (int)resourceSlot);
    }
    g_resourceCacheManager.selectedSlot = resourceSlot;
    g_resourceCacheManager.slotProtected[resourceSlot] = 1;
}

s32 Cache_FinishResourceSlot(void) {
    s32 result = 0;

    if (is_slot(g_resourceCacheManager.selectedSlot)) {
        result = g_resourceCacheManager.slotProtected[g_resourceCacheManager.selectedSlot];
    }
    g_resourceCacheManager.selectedSlot = -1;
    return result;
}

void Cache_MarkResourceInUse(s32 unused0, CacheResourceNode *resource) {
    (void)unused0;
    const s32 index = g_resourceCacheManager.selectedSlot;
    u32 mask;

    if (is_slot(index) && g_resourceCacheManager.slotProtected[index] != 0) {
        mask = index != 0 ? 0x400U : 0x200U;
        if ((resource->flags & mask) == 0U) {
            resource->flags |= mask;
            g_resourceSlotActivity[index]++;
        }
    }
}
