#include "PORT/STORAGE_VIEW.H"
#include "TYPES.H"
#include <stddef.h>
#include "COMMON/MANAGER.H"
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

struct CacheResourceBlockView *Cache_AllocateResource(s32 unusedCache, s32 byteCount, u32 allocationFlags, void *context) {
    struct CacheResourceBlockView *resource;
    s32 requestedBytes;
    u32 requestedFlags;
    void *evictedResource;

    requestedBytes = byteCount;
    requestedFlags = allocationFlags;
    evictedResource = context;
    resource = Cache_AllocateResourceNodeStorage(0, requestedBytes, requestedFlags);
    return resource;
}

struct CacheResourceBlockView *Cache_AllocateResourceAt(void *address, void *requestedAddress, s32 byteCount, char *name) {
    struct CacheResourceBlockView *allocatedResource;
    void *allocatedAddress;

    allocatedResource = Cache_AcquireResourceNodeWithEviction(0, 0U);
    if (allocatedResource != 0) {
        allocatedAddress = Heap_AllocateAtAddress(&g_runtimeHeap, requestedAddress, byteCount);
        allocatedResource->data = allocatedAddress;
        if (allocatedAddress != NULL) {
            allocatedResource->second = byteCount;
            allocatedResource->fourth |= 3;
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
    CacheResourceNode *resourceNode;

    resourceNode = resource;
    Cache_TouchResource(0, resourceNode);
    resourceNode->references += 1;
    resourceNode->flags |= 0x100;
}

void Cache_UnlockResource(void *cacheContext, CacheResourceNode *resource) {
    CacheResourceNode *resourceNode;

    resourceNode = resource;
    resourceNode->references -= 1;
    if (resourceNode->references == 0) {
        resourceNode->flags &= ~0x100;
    }
}

void Cache_ReleaseResource(void *cacheContext, void *resource) {

    Cache_ReleaseResourceCompletely(0, resource);
}

void Cache_DrainAndCompactResources(s32 unusedHeap) {

    Cache_WaitForResourceSlotRelease();
    while (Cache_SelectAllocationCandidate(0, 0, 0) != 0) {
    }
    Cache_CompactResourceHeap(0, 1);
}

void Cache_SelectResourceSlot(s32 unused, s32 resourceSlot) {
    ResourceLockState *base;

    g_resourceSlotLockState = resourceSlot;
    g_resourceSlotProtected[resourceSlot] = 1;
}

s32 Cache_FinishResourceSlot(void) {
    s32 *base;
    s32 result;

    base = &g_resourceSlotLockState;
    result = *(s32 *)((char *)g_resourceSlotProtected + (*base << 2));
    *base = -1;
    return result;
}

void Cache_MarkResourceInUse(s32 unused0, CacheResourceNode *resource) {
    s32 index;
    s32 mask;
    s32 flags;
    s32 *base;

    base = &g_resourceSlotLockState;
    index = *base;

    if (g_resourceSlotProtected[index] != 0) {
        mask = 0x200;
        if (index != 0) {
            mask = 0x400;
        }
        flags = resource->flags;
        if (!(flags & mask)) {
            resource->flags = flags | mask;
            g_resourceSlotActivity[index]++;
        }
    }

}
