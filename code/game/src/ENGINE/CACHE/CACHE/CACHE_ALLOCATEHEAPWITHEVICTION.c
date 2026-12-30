extern void *g_resourceAllocationCandidate;
#include "PORT/ANIM_CLIP.H"
#include <stddef.h>
#include <stdint.h>
#include "COMMON/RESOURCE_CACHE.H"
#include "COMMON/MANAGER.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SCENE/CACHE_ALLOCATEHEAPWITHEVICTION.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"

extern void Cache_DetachResourceRequest(void *unused0, void *resourceCacheEntry);

#line 22

extern void Cache_ReleasePendingResourceEntry(s32 unusedCache, void *entryAddress);







void Cache_ReleaseResourceCompletely(void *unused, void *address) {
    (void)unused;
    CMemEntry *resource = address;

    resource->references = 0;
    resource->flags = (s32)((u32)resource->flags & ~(2U | 0x100U));
    if (!((u32)resource->flags & 0x702U)) {
        Cache_DetachResourceRequest(0, resource);
        Heap_FreeAllocation(&g_runtimeHeap, resource->resource);
        Cache_ReleasePendingResourceEntry(0, resource);
#line 54
    }
}

void *Cache_AcquirePendingResourceEntry(s32 unused0, s32 requestFlags) {
    (void)unused0;
    extern void *g_resourceFreeNodeStack;
    struct CMemEntry *cacheEntry;


    if (g_resourceFreeNodeCount == 0) {
        return 0;
    }
    g_resourceFreeNodeCount -= 1;
    cacheEntry = ((struct CMemEntry *)(((void **)(g_resourceFreeNodeStack))[g_resourceFreeNodeCount]));
    cacheEntry->flags = 0x800;
    cacheEntry->references = 0;
    cacheEntry->resource = 0;
    cacheEntry->callback = 0;
    cacheEntry->pending = 0;
    cacheEntry->owner = 0;
    cacheEntry->lastUsed = g_resourceActivityState.count;
    List_PrependIntrusive(&g_resourceRecencyList, cacheEntry);
    cacheEntry->flags = (s32)((u32)cacheEntry->flags | ((u32)requestFlags & 0xCU));
    {
        /* A new owner of the node: the native animation clip decoded for an earlier owner is gone. */
        Anim_ClipDropNode(cacheEntry);
    }
#line 99
    return cacheEntry;
}

void Cache_ReleasePendingResourceEntry(s32 unused0, void *entryAddress) {
    (void)unused0;
    extern void *g_resourceFreeNodeStack;
    {
        /* The node leaves the cache: the native animation clip decoded from its block goes with it. */
        Anim_ClipDropNode((const void *)entryAddress);
    }
    List_RemoveIntrusive((void *)&g_resourceRecencyList, ((void *)(entryAddress)));
#line 82
    if ((u32)(((CachedResource *)(entryAddress)))->flags & 0x1000U) {
#line 83
        List_RemoveIntrusive(&g_resourcesByAddress, ((void *)(entryAddress)));
#line 84
    }
    if (g_resourceAllocationCandidate == entryAddress) {
        g_resourceAllocationCandidate = 0;
    }
    (((CachedResource *)(entryAddress)))->flags = 0;
    ((((void **)(g_resourceFreeNodeStack))[g_resourceFreeNodeCount]) = (void *)entryAddress);
#line 90
    g_resourceFreeNodeCount += 1;
}

int Cache_SelectAllocationCandidate(int unused, int keepRecent, int allocationFlags) {
    (void)unused;
    int effectiveKeepRecent = keepRecent;
    if ((u32)allocationFlags & 0x10U) {
        effectiveKeepRecent = 0;
    }
    return Cache_EvictResource(0, 2, effectiveKeepRecent);
}

/* Allocates from the top of the heap when fromBack is set, otherwise from the front. */
static void *allocate_block(s32 byteCount, s32 fromBack) {
    if (fromBack != 0) {
        return Heap_AllocateFromBack(&g_runtimeHeap, byteCount);
    }
    return Heap_AllocateFromFront(&g_runtimeHeap, byteCount);
}

void *Cache_AllocateHeapWithEviction(s32 unusedCache, u32 byteCount, s32 allocatorSelection, u32 evictionFlags)
{
    void *result;
    u32 freed = 0;

    (void)unusedCache;
    /* A size past 32 signed bits fits no heap: it must not evict the whole cache first. */
    if (byteCount > (u32)INT32_MAX) {
        return NULL;
    }
    result = allocate_block((s32)byteCount, allocatorSelection);
    if (result == NULL) {
        evictionFlags &= 0x10U;
        do {
            freed = (u32)Cache_EvictResource(0, 2, evictionFlags == 0U);
        } while (freed != 0U && freed < byteCount);
        if (freed >= byteCount) {
            result = allocate_block((s32)byteCount, allocatorSelection);
        }
    }
    return result;
}

void Cache_InsertResourceByAddress(s32 unused, void *object) {
    (void)unused;
    CacheEvictionNode *node = object;
    CacheEvictionNode *scan;

    scan = ((CacheEvictionNode *)(g_resourcesByAddress.head));
#line 146
    while (scan != 0) {
        if (scan->start > node->start) {
            List_InsertBeforeIntrusive(&g_resourcesByAddress, scan, node);
#line 149
            break;
        }
        scan = ((CacheEvictionNode *)(scan->next));
#line 152
    }
    if (scan == 0) {
        List_AppendIntrusive(&g_resourcesByAddress, node);
    }
    node->flags |= 0x1000U;
}

void Cache_ClearCurrentResourceSlot(void) {
    const s32 slot = g_resourceCacheManager.selectedSlot;

    /* No frame is being built while no slot is selected, so there is nothing to drop. */
    if (slot != 0 && slot != 1) {
        return;
    }
    Cache_ClearResourceSlotProtection(0, slot);
    g_resourceCacheManager.slotProtected[slot] = 0;
}
