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
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resourceFreeNodeStack;
#else
#line 26
#undef g_resourceFreeNodeStack
extern GUEST_PTR_FIELD(void *) g_resourceFreeNodeStack;
#define g_resourceFreeNodeStack STORAGE_VIEW(g_resourceFreeNodeStack, CMemEntry **)
#endif
extern s32 Heap_FreeAllocation(void *, void *);
#line 33
extern unsigned char g_runtimeHeap[];
#define g_runtimeHeap STORAGE_VIEW(g_runtimeHeap, s32 [3])
extern int g_resourceRecencyList;
#define g_resourceRecencyList STORAGE_VIEW(g_resourceRecencyList, char)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resourceAllocationCandidate;
#else
#line 30
extern CMemEntry *g_resourceAllocationCandidate;
#endif
#include "COMMON/OS_TIMER_INTERRUPT_INTERNALS.H"

#include "COMMON/ENTRYRECAT18V3.H"
/* The resource manager record at g_resourceCacheManager: node array, free-slot stack, link records, lists and its lock queue.
 * count (0xBDC) and stamp (0xC20) are the Pool fields used by Cache_AcquirePendingResourceEntry. */
#include "COMMON/RESOURCE_CACHE.H"
extern void *Heap_AllocateFromFront(HeapFreeBlockList *heap, s32 request);
extern s32 Mutex_InitializeQueueLock(OSMesgQueue *);
extern u32 Defs_GetMemorySize(void);
extern void osCreateThread(void *, s32, void *, void *, void *, s32);
extern void HashTable_InitializeResourceTable(s32);
extern s32 g_Cache_RunResourceCompletionWorkerPackedAddress24;
extern s32 g_resourceCompletionWorkerPriority;
extern s32 g_resourceCompletionWorkerStack;
extern int g_resourceCacheNodeCapacity;
extern Manager g_resourceRequestManager;
extern struct ResMgr g_resourceCacheManager;

void Cache_InitializeResourceCache(s32 unused, s32 count) {
    u32 mask;
    u32 unlockMask;
    u32 i;
    void *thread;
    Mutex_InitializeQueueLock(&g_resourceHeapLockQueue);
    mask = __osDisableInt();
    g_resourceHeapLockUsers += 1;
    if (g_resourceHeapLockUsers != 1) {
        __osRestoreInt(mask);
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
        __osRestoreInt(mask);
    }
#if __SIZEOF_POINTER__ > 4
    n64c_scene_assets_reset(); /* the node pool starts empty: no handle outlives the nodes that held them */
#endif
    g_resourceCacheNodeCapacity = 1024;
    if (Defs_GetMemorySize() > 0x400000) {
        g_resourceCacheNodeCapacity *= 2;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_resourceCacheManager.nodes, (struct CMemEntry *)Heap_AllocateFromFront(&g_runtimeHeap, g_resourceCacheNodeCapacity * sizeof(struct CMemEntry)));
    GUEST_SET(g_resourceCacheManager.slots, (struct CMemEntry **)Heap_AllocateFromFront(&g_runtimeHeap, g_resourceCacheNodeCapacity * sizeof(N64cGuestPtr)));
    GUEST_SET(g_resourceCacheManager.links, (struct ResLink *)Heap_AllocateFromFront(&g_runtimeHeap, g_resourceCacheNodeCapacity * 44));
#else
#line 67
    g_resourceCacheManager.nodes = (struct CMemEntry *)Heap_AllocateFromFront(&g_runtimeHeap, g_resourceCacheNodeCapacity * sizeof(struct CMemEntry));
    g_resourceCacheManager.slots = (struct CMemEntry **)Heap_AllocateFromFront(&g_runtimeHeap, g_resourceCacheNodeCapacity * sizeof(void *));
    g_resourceCacheManager.links = (struct ResLink *)Heap_AllocateFromFront(&g_runtimeHeap, g_resourceCacheNodeCapacity * 44);
#endif
#line 70
    osCreateMesgQueue(&g_resourceCacheManager.lock, g_resourceCacheManager.lockSlot, 1);
    g_resourceCacheManager.reservedWord44 = 0;
    g_resourceCacheManager.reservedWord40 = 0;
    List_InitializeIntrusive(&g_resourceCacheManager.entries, 24, 28);
    List_InitializeIntrusive(&g_resourceCacheManager.recent, 32, 36);
    g_resourceCacheManager.count = 0;
    for (i = 0; i < g_resourceCacheNodeCapacity; i++) {
#if __SIZEOF_POINTER__ > 4
        struct CMemEntry *node = &GUEST_GET(g_resourceCacheManager.nodes, struct CMemEntry *)[i];
#else
#line 77
        struct CMemEntry *node = &g_resourceCacheManager.nodes[i];
#endif
#line 78
        node->flags = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_resourceCacheManager.slots, N64cGuestPtr *)[i], node);
#else
#line 79
        g_resourceCacheManager.slots[i] = node;
#endif
#line 80
        g_resourceCacheManager.count += 1;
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
    List_InitializeIntrusive(&g_resourceCacheManager.freeLinks, 40, 36);
    List_InitializeIntrusive(&g_resourceCacheManager.listBAC, 40, 36);
    List_InitializeIntrusive(&g_resourceCacheManager.listBC0, 40, 36);
    for (i = 0; i < g_resourceCacheNodeCapacity; i++) {
#if __SIZEOF_POINTER__ > 4
        struct ResLink *link = &GUEST_GET(g_resourceCacheManager.links, struct ResLink *)[i];
#else
#line 97
        struct ResLink *link = &g_resourceCacheManager.links[i];
#endif
#line 98
        link->owner = 0;
        List_AppendIntrusive(&g_resourceCacheManager.freeLinks, link);
    }
    HashTable_InitializeResourceTable(g_resourceCacheNodeCapacity);
    osCreateMesgQueue(&g_resourceRequestManager.requests, g_resourceRequestManager.requestMessages, 64);
    unlockMask = __osDisableInt();
    g_resourceHeapLockUsers -= 1;
    if (g_resourceHeapLockUsers != 0) {
        __osRestoreInt(unlockMask);
        osSendMesg((OSMesgQueue *)g_resourceRequestManager.lock, 0, 1);
    } else {
        __osRestoreInt(unlockMask);
    }
    /* thread block g_resourceCompletionWorkerStack - 0x348 followed by its 0x800-byte stack at g_resourceCompletionWorkerStack */
    XPlus_FillMemory(&g_resourceCompletionWorkerStack, count, 0x800);
    thread = (char *)&g_resourceCompletionWorkerStack - (((char *)&((struct ResMgr *)0)->completionWorkerStack - (char *)0) - ((char *)&((struct ResMgr *)0)->completionWorker - (char *)0));
    osCreateThread(thread, count, &g_Cache_RunResourceCompletionWorkerPackedAddress24, 0, (char *)&g_resourceCompletionWorkerStack + sizeof(((struct ResMgr *)0)->completionWorkerStack), g_resourceCompletionWorkerPriority);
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

#if __SIZEOF_POINTER__ > 4
    for (node = GUEST_GET(g_resourceCompactionEntries, CMemEntry *); node != 0; node = GUEST_GET(node->next, CMemEntry *)) {
#else
#line 136
    for (node = g_resourceCompactionEntries; node != 0; node = node->next) {
#endif
#line 137
        if (!(node->flags & 0x702)) {
            if ((u32)(g_resourceCacheFrameStamp.value - node->lastUsed) >= 5) {
                return node;
            }
            *recent = node;
            break;
        }
    }
#if __SIZEOF_POINTER__ > 4
    for (; node != 0; node = GUEST_GET(node->next, CMemEntry *)) {
#else
#line 145
    for (; node != 0; node = node->next) {
#endif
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

    if (((struct Pool *)&g_resourceFreeNodeCount)->count == 0) {
        return 0;
    }
    ((struct Pool *)&g_resourceFreeNodeCount)->count -= 1;
#if __SIZEOF_POINTER__ > 4
    cacheEntry = GUEST_GET(GUEST_GET(g_resourceFreeNodeStack, N64cGuestPtr *)[((struct Pool *)&g_resourceFreeNodeCount)->count], struct CMemEntry *);
#else
#line 170
    cacheEntry = g_resourceFreeNodeStack[((struct Pool *)&g_resourceFreeNodeCount)->count];
#endif
    cacheEntry->flags = 0x800;
    cacheEntry->references = 0;
    cacheEntry->resource = 0;
    cacheEntry->callback = 0;
    cacheEntry->pending = 0;
    cacheEntry->owner = 0;
    cacheEntry->lastUsed = g_resourceCacheManager.stamp;
    List_PrependIntrusive((char *)&g_resourceFreeNodeCount - (((char *)&((struct ResMgr *)0)->count - (char *)0) - ((char *)&((struct ResMgr *)0)->entries - (char *)0)), cacheEntry);
    cacheEntry->flags |= (byteCount & 0xC);
    return cacheEntry;
}


extern void Defs_MoveMemory(u8 *split, u8 *source, s32 byteCount);

extern void List_InsertBeforeIntrusive(void *, s32, s32);

/* Looks up a key in the hash table under the queue lock and, if found, bumps the object's reference count, flags it, stamps it and passes it to List_MoveIntrusiveToHead, returning the object. Adapted from Cache_TouchResourceByKey, with the count/flag updates added and the object returned. */







extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, struct MemoryUsageStats)


extern void List_MoveIntrusiveToHead(void *, s32);

void Cache_WaitForResourceSlotRelease(void) {
    s32 lockReleaseCount;
    s32 lockClaimCount;
    s32 slotCursor;
    s32 i;
    s32 pendingReleaseCount;
    u32 reacquireInterruptMask;
    u32 mask;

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
        mask = __osDisableInt();
        lockReleaseCount = g_resourceHeapLockUsers - 1;
        g_resourceHeapLockUsers = lockReleaseCount;
        if (lockReleaseCount != 0) {
            __osRestoreInt(mask);
            osSendMesg(&g_resourceHeapLockQueue, 0, 1);
            i = 0;
        } else {
            __osRestoreInt(mask);
            i = 0;
        }
        if (pendingReleaseCount > 0) {
            do {
                osRecvMesg(&g_resourceCompletionWakeQueue, 0, 1);
                i += 1;
            } while (i < pendingReleaseCount);
        }
        reacquireInterruptMask = __osDisableInt();
        lockClaimCount = g_resourceHeapLockUsers + 1;
        g_resourceHeapLockUsers = lockClaimCount;
        if (lockClaimCount != 1) {
            __osRestoreInt(reacquireInterruptMask);
            osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
            return;
        }
        __osRestoreInt(reacquireInterruptMask);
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
#if __SIZEOF_POINTER__ > 4
        result = n64c_scene_node_release_word((u32)node->resource) ? 0 : Heap_FreeAllocation(&g_runtimeHeap, GUEST_PTR(node->resource, void *));
#else
#line 271
        result = Heap_FreeAllocation(&g_runtimeHeap, GUEST_PTR(node->resource, void *));
#endif
#line 272
        List_RemoveIntrusive(&g_resourceRecencyList, node);
        if (node->flags & 0x1000) {
            List_RemoveIntrusive(&g_resourcesByAddress, node);
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_resourceAllocationCandidate, CMemEntry *) == node) {
#else
#line 276
        if (g_resourceAllocationCandidate == node) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(g_resourceAllocationCandidate, 0);
#else
#line 277
            g_resourceAllocationCandidate = 0;
#endif
            node->flags = 0;
        } else {
            node->flags = 0;
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_resourceFreeNodeStack, N64cGuestPtr *)[g_resourceFreeNodeCount], node);
#else
#line 283
        *(CMemEntry **)(g_resourceFreeNodeCount * 4 + (char *)g_resourceFreeNodeStack) = node;
#endif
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
    u32 split;
    s32 *arena_end;
    s32 *arena;
    s32 *pool;

    List_InitializeIntrusive(&queue, 32, 36);
    if (compactAll != 0 || ((s32 *)&g_resourceAllocationCandidate)[0] == 0) {
#if __SIZEOF_POINTER__ > 4
        ((s32 *)&g_resourceAllocationCandidate)[0] = ((s32)GUEST_GET_WORD(g_resourceCacheManager.recent.head));
        if (((s32)GUEST_GET_WORD(g_resourceCacheManager.recent.head)) == 0) {
#else
#line 315
        ((s32 *)&g_resourceAllocationCandidate)[0] = (s32)g_resourceCacheManager.recent.head;
        if ((s32)g_resourceCacheManager.recent.head == 0) {
#endif
#line 317
            goto drain;
        }
    }

    pool = (s32 *)&g_resourceAllocationCandidate;
    arena_end = &g_runtimeHeap[2];
    arena = arena_end - 2;
    do {
#if __SIZEOF_POINTER__ > 4
        node = GUEST_PTR(pool[0], CacheEvictionNode *);
#else
#line 325
        node = (CacheEvictionNode *)pool[0];
#endif
#line 326
        pool[0] = *(s32 *)&node->next;
        if (!(*(s32 *)&node->flags & 0x701) && (u32)(*arena_end + 32) < node->start) {
#if __SIZEOF_POINTER__ > 4
            Heap_FreeAllocation(arena, GUEST_PTR(node->start, void *));
            split = GUEST_WORD(u32, Heap_AllocateFromFront(arena, node->end));
            if (split < node->start) {
                Defs_MoveMemory(GUEST_PTR(split, u8 *), GUEST_PTR(node->start, u8 *), node->end);
#else
#line 328
            Heap_FreeAllocation(arena, GUEST_PTR(node->start, void *));
            split = GUEST_WORD(int, Heap_AllocateFromFront(arena, node->end));
            if (split < node->start) {
                Defs_MoveMemory(GUEST_PTR(split, void *), GUEST_PTR(node->start, void *), node->end);
#endif
#line 332
                node->start = split;
                List_RemoveIntrusive(&pool[7], node);
                List_AppendIntrusive(&queue, node);
            }
            if (compactAll == 0) {
                break;
            }
        }
    } while (((s32 *)&g_resourceAllocationCandidate)[0] != 0);

drain:
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(queue.head, CacheEvictionNode *);
#else
#line 343
    node = queue.head;
#endif
#line 344
    while (node != 0) {
#if __SIZEOF_POINTER__ > 4
        next = GUEST_GET(node->next, CacheEvictionNode *);
#else
#line 345
        next = node->next;
#endif
#line 346
        List_DropIntrusiveHead(&queue);
#if __SIZEOF_POINTER__ > 4
        scan = GUEST_GET(g_resourcesByAddress.head, CacheEvictionNode *);
#else
#line 347
        scan = g_resourcesByAddress.head;
#endif
#line 348
        while (scan != 0) {
            if (scan->start > node->start) {
#if __SIZEOF_POINTER__ > 4
                List_InsertBeforeIntrusive(&g_resourcesByAddress, GUEST_WORD(s32, scan), GUEST_WORD(s32, node));
#else
#line 350
                List_InsertBeforeIntrusive(&g_resourcesByAddress, (s32)scan, (s32)node);
#endif
#line 351
                break;
            }
#if __SIZEOF_POINTER__ > 4
            scan = GUEST_GET(scan->next, CacheEvictionNode *);
#else
#line 353
            scan = scan->next;
#endif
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
    u32 mask;
    u32 releaseInterruptMask;
    HashNode *node;
    void *value;
    void **out;
    struct IntrusiveList *object;

    mask = __osDisableInt();
    lockClaimCount = g_resourceHeapLockUsers + 1;
    g_resourceHeapLockUsers = lockClaimCount;
    if (lockClaimCount != 1) {
        __osRestoreInt(mask);
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
        __osRestoreInt(mask);
    }

    out = &value;
#if __SIZEOF_POINTER__ > 4
    node = GUEST_PTR((GUEST_WORD(s32, GUEST_GET(g_resourceHashBuckets, CacheHashEntry *)) +
        ((((resourceKey << 5) ^ ((u32)resourceKey >> 1) ^ ((u32)resourceKey >> 9) ^
           ((u32)resourceKey >> 17)) & g_resourceHashEvenIndexMask.value) * 16)), HashNode *);
#else
#line 384
    node = (HashNode *)((s32)g_resourceHashBuckets +
        ((((resourceKey << 5) ^ ((u32)resourceKey >> 1) ^ ((u32)resourceKey >> 9) ^
           ((u32)resourceKey >> 17)) & g_resourceHashEvenIndexMask.value) * 16));
#endif
#line 387
    if (node->key != resourceKey) {
        goto not_initial;
    }
#if __SIZEOF_POINTER__ > 4
    value = GUEST_GET(node->value, void *);
#else
#line 390
    value = node->value;
#endif
#line 391
    goto found;
loop_found:
#if __SIZEOF_POINTER__ > 4
    *out = GUEST_GET(node->value, void *);
#else
#line 393
    *out = node->value;
#endif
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
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(node->next, HashNode *);
#else
#line 404
    node = node->next;
#endif
#line 405
    if (node != 0) {
        goto loop;
    }
found:

    object = 0;
    if (value != 0) {
#if __SIZEOF_POINTER__ > 4
        object = GUEST_GET(*(N64cGuestPtr *)value, void *);
#else
#line 411
        object = *(void **)value;
#endif
        object->prevOffset += 1;
        object->nextOffset |= 0x100;
        object->count = g_resourceCacheFrameStamp.value;
#if __SIZEOF_POINTER__ > 4
        List_MoveIntrusiveToHead(&g_resourceRecencyList, GUEST_WORD(s32, object));
#else
#line 416
        List_MoveIntrusiveToHead(&g_resourceRecencyList, GUEST_WORD(int, object));
#endif
#line 417
    }

    releaseInterruptMask = __osDisableInt();
    lockReleaseCount = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = lockReleaseCount;
    if (lockReleaseCount != 0) {
        __osRestoreInt(releaseInterruptMask);
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
        __osRestoreInt(releaseInterruptMask);
    }
    return object;
}
