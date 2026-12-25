#include <stddef.h>
#include <stddef.h>
#include "include_asm.h"
#include "COMMON/MANAGER.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/S1.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "SCENE/CACHE_INITIALIZERESOURCECACHE.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "COMMON/ENTRYRECAT18V3.H"

/* One declaration per symbol for the whole unit; the functions below used to redeclare them locally with
 * conflicting types, which only the MIPS compiler accepted. */
extern void *g_resourceFreeNodeStack;
#line 33
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
extern void *g_resourceAllocationCandidate;

#include "COMMON/ENTRYRECAT18V3.H"
#include "COMMON/RESOURCE_CACHE.H"
extern u32 Defs_GetMemorySize(void);
extern void HashTable_InitializeResourceTable(s32);
extern int g_resourceCacheNodeCapacity;
extern Manager g_resourceRequestManager;

/**
 * Builds the resource cache: the node pool, the load request pool, the recency and address lists and the hash table.
 * Loads run through the Sys_Jobs queue that Cache_LoadStart binds, so no thread starts here.
 * @param unused Unused cache argument kept for the call shape.
 * @param count Unused thread id kept for the call shape.
 */
void Cache_InitializeResourceCache(s32 unused, s32 count) {
    u32 i;

    (void)unused;
    (void)count;
    g_resourceCacheNodeCapacity = 1024;
    if (Defs_GetMemorySize() > 0x400000) {
        g_resourceCacheNodeCapacity *= 2;
    }
    g_resourceCacheManager.nodes = (struct CMemEntry *)Heap_AllocateFromFront(&g_runtimeHeap, (s32)((size_t)g_resourceCacheNodeCapacity * sizeof(struct CMemEntry)));
    g_resourceFreeNodeStack = Heap_AllocateFromFront(&g_runtimeHeap, (s32)((size_t)g_resourceCacheNodeCapacity * sizeof(void *)));
    g_resourceCacheManager.links = (struct ResourceLoadRequest *)Heap_AllocateFromFront(&g_runtimeHeap, (s32)((size_t)g_resourceCacheNodeCapacity * sizeof(struct ResourceLoadRequest)));
    g_resourceSlotOwners[0] = g_resourceSlotOwners[1] = 0;
    List_InitializeIntrusive(&g_resourceRecencyList, (s32)offsetof(struct CMemEntry, next), (s32)offsetof(struct CMemEntry, key));
    List_InitializeIntrusive(&g_resourcesByAddress, (s32)offsetof(struct CMemEntry, pending), (s32)offsetof(struct CMemEntry, callback));
    g_resourceFreeNodeCount = 0;
    for (i = 0; i < g_resourceCacheNodeCapacity; i++) {
        struct CMemEntry *node = &((struct CMemEntry *)(g_resourceCacheManager.nodes))[i];
        node->flags = 0;
        ((((void **)(g_resourceFreeNodeStack))[i]) = (node));
        g_resourceFreeNodeCount += 1;
    }
    g_resourceCacheManager.slotProtected[0] = g_resourceCacheManager.slotProtected[1] = 1;
    g_resourceCacheManager.selectedSlot = -1;
    g_resourceSlotActivity[0] = g_resourceSlotActivity[1] = 0;
    g_resourceAllocationCandidate = 0;
    g_resourceActivityState.active = 1;
    g_resourceActivityState.count = 0;
    List_InitializeIntrusive(&g_resourceAvailableRequests, (s32)offsetof(struct ResourceLoadRequest, prev), (s32)offsetof(struct ResourceLoadRequest, next));
    List_InitializeIntrusive(&g_resourcePendingRequests, (s32)offsetof(struct ResourceLoadRequest, prev), (s32)offsetof(struct ResourceLoadRequest, next));
    List_InitializeIntrusive(&g_resourceCompletionRequests, (s32)offsetof(struct ResourceLoadRequest, prev), (s32)offsetof(struct ResourceLoadRequest, next));
    for (i = 0; i < g_resourceCacheNodeCapacity; i++) {
        struct ResourceLoadRequest *link = &((struct ResourceLoadRequest *)(g_resourceCacheManager.links))[i];
        link->owner = 0;
        List_AppendIntrusive(&g_resourceAvailableRequests, link);
    }
    HashTable_InitializeResourceTable(g_resourceCacheNodeCapacity);
}

/* Reclaims one pool node: walks g_resourceRecencyList from its tail, the node used longest ago, to the first unlocked node
 * (none of flags 0x702) last used five or more frames ago, falling back unless keep_recent is set to the first unlocked node
 * even if recent; the node's resource is released through Cache_DetachResourceRequest and Heap_FreeAllocation, it is unlinked
 * from its lists, cleared, and pushed back on the free stack, returning Heap_FreeAllocation's result (0 when no
 * node could be reclaimed). */




extern void Cache_DetachResourceRequest(void *, CMemEntry *);

static inline CMemEntry *find_stale(CMemEntry **recent) {
    CMemEntry *node;

    for (node = ((CMemEntry *)(g_resourceRecencyList.tail)); node != 0; node = ((CMemEntry *)(node->next))) {
#line 137
        if (!((u32)node->flags & 0x702U)) {
            if ((u32)(g_resourceActivityState.count - node->lastUsed) >= 5U) {
                return node;
            }
            *recent = node;
            break;
        }
    }
    for (; node != 0; node = ((CMemEntry *)(node->next))) {
#line 146
        if (!((u32)node->flags & 0x702U) && (u32)(g_resourceActivityState.count - node->lastUsed) >= 5U) {
            return node;
        }
    }
    return 0;
}

/* Allocates a node from the free pool g_resourceFreeNodeCount (as Cache_AcquirePendingResourceEntry does: pops it, resets its fields,
 * stamps the current frame and links it through List_PrependIntrusive with the caller's 0xC flags); when the pool
 * is empty it runs the collector Cache_EvictResource (keeping the 0x10-flagged kind) and retries once, returning
 * 0 when nothing could be freed. Adapted by inlining Cache_AcquirePendingResourceEntry as a static helper. */






static inline void *pool_alloc(s32 byteCount) {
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
    cacheEntry->flags = (s32)((u32)cacheEntry->flags | ((u32)byteCount & 0xCU));
    return cacheEntry;
}


extern void Defs_MoveMemory(u8 *split, u8 *source, s32 byteCount);


/* Looks up a key in the hash table under the queue lock and, if found, bumps the object's reference count, flags it, stamps it and passes it to List_MoveIntrusiveToHead, returning the object. Adapted from Cache_TouchResourceByKey, with the count/flag updates added and the object returned. */










extern void Cache_AcknowledgeResourceSlotRelease(s32 unused, s32 request);

/**
 * Releases the resource slots that a frame still holds. A frame is built and captured on the simulation thread, so a
 * slot that is still marked in use has no reader left and is released at once.
 */
void Cache_WaitForResourceSlotRelease(void) {
    s32 slotCursor;

    for (slotCursor = 0; slotCursor < 2; slotCursor++) {
        if (g_resourceSlotActivity[slotCursor] == 0) {
            continue;
        }
        if (g_resourceCacheManager.selectedSlot != slotCursor) {
            g_resourceSlotOwners[slotCursor] = 1;
            Cache_AcknowledgeResourceSlotRelease(0, slotCursor);
            continue;
        }
        g_resourceCacheManager.slotProtected[slotCursor] = 0;
        Cache_ClearResourceSlotProtection(0, slotCursor);
    }
}

s32 Cache_EvictResource(s32 unused0, s32 unused1, s32 keep_recent) {
    CMemEntry *recent;
    CMemEntry *node;
    s32 result;

    recent = 0;
    node = find_stale(&recent);
    if (node == 0) {
        if (keep_recent == 0) {
            node = recent;
        }
    }
    if (node != 0) {
        Cache_DetachResourceRequest(0, node);
        result = Heap_FreeAllocation(&g_runtimeHeap, node->resource);
#line 272
        List_RemoveIntrusive(&g_resourceRecencyList, node);
        if ((u32)node->flags & 0x1000U) {
            List_RemoveIntrusive(&g_resourcesByAddress, node);
        }
        if (((CMemEntry *)(g_resourceAllocationCandidate)) == node) {
            ((g_resourceAllocationCandidate) = (0));
            node->flags = 0;
        } else {
            node->flags = 0;
        }
        ((((void **)(g_resourceFreeNodeStack))[g_resourceFreeNodeCount]) = (node));
        g_resourceFreeNodeCount++;
        return result;
    }
    return 0;
}

void *Cache_AcquireResourceNodeWithEviction(s32 unused0, s32 flags) {
    void *node;

    node = pool_alloc(flags);
    if (node == 0) {
        s32 keep = (s32)((u32)flags & 0x10U);

        if (Cache_EvictResource(0, 2, keep == 0) != 0) {
            node = pool_alloc(flags);
        }
    }
    return node;
}

void Cache_CompactResourceHeap(s32 unused, s32 compactAll) {
    IntrusiveList queue;
    CacheEvictionNode *node;
    CacheEvictionNode *next;
    CacheEvictionNode *scan;
    u8 *split;
    HeapArena_Entryrecat18v3 *arena;

    List_InitializeIntrusive(&queue, offsetof(struct CMemEntry, pending), offsetof(struct CMemEntry, callback));
    if (compactAll != 0 || g_resourceAllocationCandidate == 0) {
        g_resourceAllocationCandidate = g_resourcesByAddress.head;
        if (g_resourcesByAddress.head == 0) {
#line 317
            goto drain;
        }
    }

    arena = &g_runtimeHeap;
    do {
        node = g_resourceAllocationCandidate;
#line 326
        g_resourceAllocationCandidate = node->next;
        if (!(node->flags & 0x701U) &&(u8 *)arena->free + sizeof(HeapArenaBlock) < node->start) {
            Heap_FreeAllocation(arena, node->start);
            split = (u8 *)Heap_AllocateFromFront(arena, (s32)node->end);
            if (split < node->start) {
                Defs_MoveMemory(split, node->start, (s32)node->end);
#line 332
                node->start = split;
                List_RemoveIntrusive(&g_resourcesByAddress, node);
                List_AppendIntrusive(&queue, node);
            }
            if (compactAll == 0) {
                break;
            }
        }
    } while (g_resourceAllocationCandidate != 0);

drain:
    node = ((CacheEvictionNode *)(queue.head));
#line 344
    while (node != 0) {
        next = ((CacheEvictionNode *)(node->next));
#line 346
        List_DropIntrusiveHead(&queue);
        scan = ((CacheEvictionNode *)(g_resourcesByAddress.head));
#line 348
        while (scan != 0) {
            if (scan->start > node->start) {
                List_InsertBeforeIntrusive(&g_resourcesByAddress, scan, node);
#line 351
                break;
            }
            scan = ((CacheEvictionNode *)(scan->next));
#line 354
        }
        if (scan == 0) {
            List_AppendIntrusive(&g_resourcesByAddress, node);
        }
        node->flags |= 0x1000U;
        node = next;
    }
}

void *Cache_RetainResourceByKey(s32 unusedCache, s32 resourceKey) {
    s32 lockClaimCount;
    s32 lockReleaseCount;
    HashNode *node;
    void *value;
    void **out;
    CMemEntry *object;


    out = &value;
    node = (HashNode *)g_resourceHashBuckets + (((((u32)resourceKey << 5U) ^ ((u32)resourceKey >> 1U) ^ ((u32)resourceKey >> 9U) ^ ((u32)resourceKey >> 17U))) & g_resourceHashEvenIndexMask);
#line 387
    if (node->key != resourceKey) {
        goto not_initial;
    }
    value = ((void *)(node->value));
#line 391
    goto found;
loop_found:
    *out = ((void *)(node->value));
#line 394
    goto found;
not_initial:
    value = 0;
    if (node == 0) {
        goto found;
    }
loop:
    if (node->key == resourceKey) {
        goto loop_found;
    }
    node = ((HashNode *)(node->next));
#line 405
    if (node != 0) {
        goto loop;
    }
found:

    object = 0;
    if (value != 0) {
        object = ((void *)(*(void **)value));
        object->references += 1;
        object->flags = (s32)((u32)object->flags | 0x100U);
        object->lastUsed = g_resourceActivityState.count;
        List_MoveIntrusiveToHead(&g_resourceRecencyList, object);
#line 417
    }

    return object;
}
