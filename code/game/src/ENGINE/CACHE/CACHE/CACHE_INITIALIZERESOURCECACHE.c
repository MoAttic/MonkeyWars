#include <stddef.h>
#include "PORT/STORAGE_VIEW.H"
#include "n64c_guest_os.h"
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
#include "PORT/SCENE_ASSETS.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "RESMGR/X_PLUS.H"

/* One declaration per symbol for the whole unit; the functions below used to redeclare them locally with
 * conflicting types, which only the MIPS compiler accepted. */
extern unsigned char g_resourceCacheFrameStamp[];
#define g_resourceCacheFrameStamp STORAGE_VIEW(g_resourceCacheFrameStamp, struct MemoryUsageStats)
extern OSMesgQueue g_resourceHeapLockQueue;
extern void *g_resourceFreeNodeStack;
#line 33
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
extern IntrusiveList g_resourceRecencyList;
extern void *g_resourceAllocationCandidate;
#include "COMMON/OS_TIMER_INTERRUPT_INTERNALS.H"

#include "COMMON/ENTRYRECAT18V3.H"
/* The resource manager record at g_resourceCacheManager: node array, free-slot stack, link records, lists and its lock queue.
 * count (0xBDC) and stamp (0xC20) are the Pool fields used by Cache_AcquirePendingResourceEntry. */
#include "COMMON/RESOURCE_CACHE.H"
extern s32 Mutex_InitializeQueueLock(OSMesgQueue *);
extern u32 Defs_GetMemorySize(void);
extern void osCreateThread(void *, s32, void *, void *, void *, s32);
extern void HashTable_InitializeResourceTable(s32);
#include "SCENE/CACHE_RUNRESOURCECOMPLETIONWORKER.H"
extern s32 g_resourceCompletionWorkerPriority;
extern s32 g_resourceCompletionWorkerStack;
extern int g_resourceCacheNodeCapacity;
extern Manager g_resourceRequestManager;
extern struct ResMgr g_resourceCacheManager;

void Cache_InitializeResourceCache(s32 unused, s32 count) {
    u32 i;
    void *thread;
    static OSMesg heapLockMessage;
    osCreateMesgQueue(&g_resourceHeapLockQueue, &heapLockMessage, 1);
    g_resourceHeapLockUsers = 0;
    g_resourceHeapLockUsers += 1;
    if (g_resourceHeapLockUsers != 1) {
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }
    pack_scene_assets_reset(); /* the node pool starts empty: no handle outlives the nodes that held them */
    g_resourceCacheNodeCapacity = 1024;
    if (Defs_GetMemorySize() > 0x400000) {
        g_resourceCacheNodeCapacity *= 2;
    }
    ((g_resourceCacheManager.nodes) = ((struct CMemEntry *)Heap_AllocateFromFront(&g_runtimeHeap, g_resourceCacheNodeCapacity * sizeof(struct CMemEntry))));
    ((g_resourceFreeNodeStack) = ((struct CMemEntry **)Heap_AllocateFromFront(&g_runtimeHeap, g_resourceCacheNodeCapacity * sizeof(void *))));
    ((g_resourceCacheManager.links) = ((struct ResourceLoadRequest *)Heap_AllocateFromFront(&g_runtimeHeap, g_resourceCacheNodeCapacity * sizeof(struct ResourceLoadRequest))));
#line 70
    osCreateMesgQueue(&g_resourceCacheManager.lock, g_resourceCacheManager.lockSlot, 1);
    g_resourceCacheManager.reservedWord44 = 0;
    g_resourceCacheManager.reservedWord40 = 0;
    List_InitializeIntrusive(&g_resourceRecencyList, offsetof(struct CMemEntry, next), offsetof(struct CMemEntry, key));
    List_InitializeIntrusive(&g_resourcesByAddress, offsetof(struct CMemEntry, pending), offsetof(struct CMemEntry, callback));
    g_resourceFreeNodeCount = 0;
    for (i = 0; i < g_resourceCacheNodeCapacity; i++) {
        struct CMemEntry *node = &((struct CMemEntry *)(g_resourceCacheManager.nodes))[i];
#line 78
        node->flags = 0;
        ((((void **)(g_resourceFreeNodeStack))[i]) = (node));
#line 80
        g_resourceFreeNodeCount += 1;
    }
    g_resourceCacheManager.enabled0 = g_resourceCacheManager.enabled1 = 1;
    g_resourceCacheManager.selected = -1;
    g_resourceCacheManager.reservedWordBD4 = 0;
    g_resourceCacheManager.reservedWordBD8 = 0;
    g_resourceCacheManager.reservedWord8 = 0;
#if defined(VERSION_US)
    g_resourceCacheManager.reservedWordC1C = 0;
#else
    g_resourceCacheManager.reservedWordC1C = 1;
#endif
    g_resourceCacheManager.stamp = 0;
    List_InitializeIntrusive(&g_resourceAvailableRequests, offsetof(struct ResourceLoadRequest, prev), offsetof(struct ResourceLoadRequest, next));
    List_InitializeIntrusive(&g_resourcePendingRequests, offsetof(struct ResourceLoadRequest, prev), offsetof(struct ResourceLoadRequest, next));
    List_InitializeIntrusive(&g_resourceCompletionRequests, offsetof(struct ResourceLoadRequest, prev), offsetof(struct ResourceLoadRequest, next));
    for (i = 0; i < g_resourceCacheNodeCapacity; i++) {
        struct ResourceLoadRequest *link = &((struct ResourceLoadRequest *)(g_resourceCacheManager.links))[i];
#line 98
        link->owner = 0;
        List_AppendIntrusive(&g_resourceAvailableRequests, link);
    }
    HashTable_InitializeResourceTable(g_resourceCacheNodeCapacity);
    osCreateMesgQueue(&g_resourceRequestManager.requests, g_resourceRequestManager.requestMessages, 64);
    g_resourceHeapLockUsers -= 1;
    if (g_resourceHeapLockUsers != 0) {
        osSendMesg((OSMesgQueue *)&g_resourceHeapLockQueue, 0, 1);
    } else {
    }
    thread = &g_resourceCacheManager.completionWorker;
    Sys_TaskCreate(thread, count, g_resourceCompletionWorkerPriority, &g_resourceRequestManager, Cache_ResourceCompletionStep, 0);
    osStartThread(thread);
}





/* Reclaims one pool node: finds the first unlocked node (none of flags 0x702) in the g_resourceCompactionEntries list that
 * was last used five or more frames ago, falling back unless keep_recent is set to the first unlocked node
 * even if recent; the node's resource is released through Cache_DetachResourceRequest and Heap_FreeAllocation, it is unlinked
 * from its lists, cleared, and pushed back on the free stack, returning Heap_FreeAllocation's result (0 when no
 * node could be reclaimed). */




extern void Cache_DetachResourceRequest(void *, CMemEntry *);

static inline CMemEntry *find_stale(CMemEntry **recent) {
    CMemEntry *node;

    for (node = ((CMemEntry *)(g_resourceCompactionEntries)); node != 0; node = ((CMemEntry *)(node->next))) {
#line 137
        if (!(node->flags & 0x702)) {
            if ((u32)(g_resourceCacheFrameStamp.value - node->lastUsed) >= 5) {
                return node;
            }
            *recent = node;
            break;
        }
    }
    for (; node != 0; node = ((CMemEntry *)(node->next))) {
#line 146
        if (!(node->flags & 0x702) && (u32)(g_resourceCacheFrameStamp.value - node->lastUsed) >= 5) {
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
    cacheEntry->lastUsed = g_resourceCacheManager.stamp;
    List_PrependIntrusive(&g_resourceRecencyList, cacheEntry);
    cacheEntry->flags |= (byteCount & 0xC);
    return cacheEntry;
}


extern void Defs_MoveMemory(u8 *split, u8 *source, s32 byteCount);


/* Looks up a key in the hash table under the queue lock and, if found, bumps the object's reference count, flags it, stamps it and passes it to List_MoveIntrusiveToHead, returning the object. Adapted from Cache_TouchResourceByKey, with the count/flag updates added and the object returned. */







extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, struct MemoryUsageStats)



void Cache_WaitForResourceSlotRelease(void) {
    s32 lockReleaseCount;
    s32 lockClaimCount;
    s32 slotCursor;
    s32 i;
    s32 pendingReleaseCount;

    pendingReleaseCount = 0;
    slotCursor = 0;
    do {
        if (g_resourceSlotActivity[slotCursor] != 0) {
            if (g_resourceSlotLockState != slotCursor) {
                pendingReleaseCount += 1;
                g_resourceSlotOwners[slotCursor] = 1;
                goto block_7;
            }
            g_resourceSlotProtected[slotCursor] = 0;
            Cache_ClearResourceSlotProtection(0, slotCursor);
            slotCursor += 1;
        } else {
block_7:
            slotCursor += 1;
        }
    } while (slotCursor < 2);
    if (pendingReleaseCount != 0) {
        lockReleaseCount = g_resourceHeapLockUsers - 1;
        g_resourceHeapLockUsers = lockReleaseCount;
        if (lockReleaseCount != 0) {
            osSendMesg(&g_resourceHeapLockQueue, 0, 1);
            i = 0;
        } else {
            i = 0;
        }
        if (pendingReleaseCount > 0) {
            do {
                osRecvMesg(&g_resourceCacheManager.lock, 0, 1);
                i += 1;
            } while (i < pendingReleaseCount);
        }
        lockClaimCount = g_resourceHeapLockUsers + 1;
        g_resourceHeapLockUsers = lockClaimCount;
        if (lockClaimCount != 1) {
            osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
            return;
        }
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
        result = pack_scene_node_release_word((uintptr_t)node->resource) ? 0 : Heap_FreeAllocation(&g_runtimeHeap, node->resource);
#line 272
        List_RemoveIntrusive(&g_resourceRecencyList, node);
        if (node->flags & 0x1000) {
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
        s32 keep = flags & 0x10;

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
        if (!(*(s32 *)&node->flags & 0x701) && (u8 *)arena->free + sizeof(HeapArenaBlock) < node->start) {
            Heap_FreeAllocation(arena, node->start);
            split = (u8 *)Heap_AllocateFromFront(arena, node->end);
            if (split < node->start) {
                Defs_MoveMemory(split, node->start, node->end);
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
        node->flags |= 0x1000;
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

    lockClaimCount = g_resourceHeapLockUsers + 1;
    g_resourceHeapLockUsers = lockClaimCount;
    if (lockClaimCount != 1) {
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }

    out = &value;
    node = (HashNode *)g_resourceHashBuckets + (((((u32)resourceKey << 5) ^ ((u32)resourceKey >> 1) ^ ((u32)resourceKey >> 9) ^ ((u32)resourceKey >> 17))) & g_resourceHashEvenIndexMask.value);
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
        object->flags |= 0x100;
        object->lastUsed = g_resourceCacheFrameStamp.value;
        List_MoveIntrusiveToHead(&g_resourceRecencyList, object);
#line 417
    }

    lockReleaseCount = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = lockReleaseCount;
    if (lockReleaseCount != 0) {
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }
    return object;
}
