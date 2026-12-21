#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESOURCE_CACHE.H"
#include "COMMON/MANAGER.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SCENE/CACHE_ALLOCATEHEAPWITHEVICTION.H"
#include "PORT/SCENE_ASSETS.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"

/* The resource manager (RESOURCE_CACHE.H): the counters below are its fields. */
extern struct ResMgr g_resourceCacheManager;


extern void Cache_DetachResourceRequest(void *unused0, struct IntrusiveList *resourceCacheEntry);

extern void Heap_FreeAllocation(void *arena, void *dataToFree);
#line 22

extern void Cache_ReleasePendingResourceEntry(s32 unusedCache, s32 entryAddress);


extern s32 g_resourceRecencyList;


extern void *Heap_AllocateFromBack(void *heap, s32 request);

extern void *Heap_AllocateFromFront(void *, s32);

extern void List_InsertBeforeIntrusive(void *, s32, s32);

void Cache_ReleaseResourceCompletely(void *unused, struct IntrusiveList *resource) {
    s32 remainingReferences;

    resource->nextOffset = resource->nextOffset & ~2;
    if (resource->prevOffset != 0) {
    loop_1:
        do {
            remainingReferences = resource->prevOffset - 1;
            resource->prevOffset = remainingReferences;
            if (remainingReferences != 0) {
                goto loop_1;
            }
            resource->nextOffset = resource->nextOffset & ~0x100;
        } while (resource->prevOffset != 0);
    }
    if (!(resource->nextOffset & 0x702)) {
        Cache_DetachResourceRequest(0, resource);
#if __SIZEOF_POINTER__ > 4
        /* A native scene node keeps a handle word here, not a guest heap block: unbinding it is its whole release. */
        if (!native_scene_node_release_word(GUEST_GET_WORD(*(N64cGuestPtr *)resource))) {
            Heap_FreeAllocation(&g_runtimeHeap, GUEST_GET(*(N64cGuestPtr *)resource, void *));
        }
        Cache_ReleasePendingResourceEntry(0, GUEST_WORD(s32, resource));
#else
#line 52
        Heap_FreeAllocation(&g_runtimeHeap, GUEST_PTR(*(s32 *) resource, void *));
        Cache_ReleasePendingResourceEntry(0, GUEST_WORD(int, resource));
#endif
#line 54
    }
}

void *Cache_AcquirePendingResourceEntry(s32 unused0, s32 requestFlags) {
#if __SIZEOF_POINTER__ > 4
    extern N64cGuestPtr g_resourceFreeNodeStack;
#else
#line 64
#undef g_resourceFreeNodeStack
    extern GUEST_PTR_FIELD(void *) g_resourceFreeNodeStack;
#define g_resourceFreeNodeStack STORAGE_VIEW(g_resourceFreeNodeStack, void **)
#endif
    struct CMemEntry *cacheEntry;
    struct Pool *pool = (struct Pool *)&g_resourceFreeNodeCount;

    if (pool->count == 0) {
        return 0;
    }
    pool->count -= 1;
#if __SIZEOF_POINTER__ > 4
    cacheEntry = GUEST_GET(GUEST_GET(g_resourceFreeNodeStack, N64cGuestPtr *)[g_resourceFreeNodeCount], struct CMemEntry *);
#else
#line 71
    cacheEntry = g_resourceFreeNodeStack[g_resourceFreeNodeCount];
#endif
    cacheEntry->flags = 0x800;
    cacheEntry->references = 0;
    cacheEntry->resource = 0;
    cacheEntry->callback = 0;
    cacheEntry->pending = 0;
    cacheEntry->owner = 0;
    cacheEntry->lastUsed = pool->useCounter;
    List_PrependIntrusive((char *)pool - (((char *)&((struct ResMgr *)0)->count - (char *)0) - ((char *)&((struct ResMgr *)0)->entries - (char *)0)), cacheEntry);
    cacheEntry->flags |= (requestFlags & 0xC);
#if __SIZEOF_POINTER__ > 4
    {
        /* A new owner of the node: the native animation clip decoded for an earlier owner is gone. */
        extern void native_anim_clip_drop_node(unsigned int nodeWord);
        native_anim_clip_drop_node(GUEST_WORD(unsigned int, cacheEntry));
    }
#endif
#line 99
    return cacheEntry;
}

void Cache_ReleasePendingResourceEntry(s32 unused0, s32 entryAddress) {
#if __SIZEOF_POINTER__ > 4
    extern N64cGuestPtr g_resourceFreeNodeStack;
#else
#line 86
#undef g_resourceFreeNodeStack
    extern GUEST_PTR_FIELD(void *) g_resourceFreeNodeStack;
#define g_resourceFreeNodeStack STORAGE_VIEW(g_resourceFreeNodeStack, void **)
#endif
#if __SIZEOF_POINTER__ > 4
    {
        /* The node leaves the cache: the native animation clip decoded from its block goes with it. */
        extern void native_anim_clip_drop_node(unsigned int nodeWord);
        native_anim_clip_drop_node((unsigned int)entryAddress);
    }
#endif
    List_RemoveIntrusive((void *)&g_resourceRecencyList, GUEST_PTR(entryAddress, void *));
#line 82
#if __SIZEOF_POINTER__ > 4
    if ((GUEST_PTR(entryAddress, CachedResource *))->flags & 0x1000) {
#else
#line 82
    if (((CachedResource *)entryAddress)->flags & 0x1000) {
#endif
#line 83
        List_RemoveIntrusive(&((IntrusiveList *)&g_resourceRecencyList)[1], GUEST_PTR(entryAddress, void *));
#line 84
    }
    if (*(&g_resourceRecencyList - 2) == entryAddress) {
        *(&g_resourceRecencyList - 2) = 0;
    }
#if __SIZEOF_POINTER__ > 4
    (GUEST_PTR(entryAddress, CachedResource *))->flags = 0;
    GUEST_SET_WORD(GUEST_GET(g_resourceFreeNodeStack, N64cGuestPtr *)[((struct Pool *)&g_resourceFreeNodeCount)->count], (u32)entryAddress);
#else
#line 88
    ((CachedResource *)entryAddress)->flags = 0;
    g_resourceFreeNodeStack[((struct Pool *)&g_resourceFreeNodeCount)->count] = (void *)entryAddress;
#endif
#line 90
    g_resourceCacheManager.count += 1;
}

int Cache_SelectAllocationCandidate(int unused, int keepRecent, int allocationFlags) {
    int effectiveKeepRecent = keepRecent;
    if (allocationFlags & 0x10) {
        effectiveKeepRecent = 0;
    }
    return Cache_EvictResource(0, 2, effectiveKeepRecent);
}

void *Cache_AllocateHeapWithEviction(s32 unusedCache, u32 byteCount, s32 allocatorSelection, u32 evictionFlags)
{
  void *result;
  s32 value = 0;
  if (allocatorSelection != 0)
  {
    result = Heap_AllocateFromBack(&g_runtimeHeap, byteCount);
  }
  else
  {
    result = Heap_AllocateFromFront(&g_runtimeHeap, byteCount);
  }
  if (result == 0)
  {
    evictionFlags &= 0x10;
    do
    {
      value = Cache_EvictResource(0, 2, evictionFlags == 0);
    }
    while ((value != 0) && (value < byteCount));
    if (value >= byteCount)
    {
      if (allocatorSelection != 0)
      {
        result = Heap_AllocateFromBack(&g_runtimeHeap, byteCount);
      }
      else
      {
        result = Heap_AllocateFromFront(&g_runtimeHeap, byteCount);
      }
    }
  }
  return result;
}

void Cache_InsertResourceByAddress(s32 unused, void *object) {
    CacheEvictionNode *node = object;
    CacheEvictionNode *scan;

#if __SIZEOF_POINTER__ > 4
    scan = GUEST_GET(g_resourcesByAddress.head, CacheEvictionNode *);
#else
#line 145
    scan = g_resourcesByAddress.head;
#endif
#line 146
    while (scan != 0) {
        if (scan->start > node->start) {
#if __SIZEOF_POINTER__ > 4
            List_InsertBeforeIntrusive(&g_resourcesByAddress, GUEST_WORD(s32, scan), GUEST_WORD(s32, node));
#else
#line 148
            List_InsertBeforeIntrusive(&g_resourcesByAddress, (s32)scan, (s32)node);
#endif
#line 149
            break;
        }
#if __SIZEOF_POINTER__ > 4
        scan = GUEST_GET(scan->next, CacheEvictionNode *);
#else
#line 151
        scan = scan->next;
#endif
#line 152
    }
    if (scan == 0) {
        List_AppendIntrusive(&g_resourcesByAddress, node);
    }
    node->flags |= 0x1000;
}

void Cache_ClearCurrentResourceSlot(void) {
    s32 *p = &g_resourceSlotLockState;
    Cache_ClearResourceSlotProtection(0, *p);
    g_resourceSlotProtected[*p] = 0;
}
