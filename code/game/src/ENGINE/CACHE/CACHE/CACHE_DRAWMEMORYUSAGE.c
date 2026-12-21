extern void *g_resourceAllocationCandidate;
#include <stddef.h>
#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
#include "COMMON/RESOURCE_CACHE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "include_asm.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/MANAGER.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "TYPES.H"
#include "COMMON/EXTERNS.H"
#include "AUDIO/HASHTABLE.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "TEXTURE/CACHE_RECYCLELOADREQUEST.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"

/* The resource manager (RESOURCE_CACHE.H): the counters below are its fields. */
extern struct ResMgr g_resourceCacheManager;

/* Activates a load request: moves it from the pending to the active list and, when its node is set, looks its key up in the request hash table; an existing request with lower priority is removed from the table and finished, releasing its node's data and node when nothing else holds them, while an existing request with at least the same priority wins and this request's node is released and the request finished, returning the existing one; otherwise, or after replacing, the request is inserted, owns its node and optionally drops the node's pending reference. The hash lookup and node release are the inline forms of Cache_RetainResourceByKey's lookup and Cache_ReleasePendingResourceEntry. */







extern s32 g_resourceRecencyList;
extern struct { void *value; } g_resourceFreeNodeStack;
#line 30
extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, u32)


extern void HashTable_SetResourceByKey(s32, ResourceLoadRequest *);

static inline void find(s32 key, ResourceLoadRequest **out) {
    CacheHashEntry *node = ((CacheHashEntry *)(g_resourceHashBuckets)) + (((key << 5) ^ ((u32)key >> 1) ^ ((u32)key >> 9) ^ ((u32)key >> 17)) & g_resourceHashEvenIndexMask);

    if (node->key == key) {
        *out = ((ResourceLoadRequest *)(node->value));
#line 41
        return;
    }
    *out = 0;
    while (node != 0) {
        if (node->key == key) {
            *out = ((ResourceLoadRequest *)(node->value));
#line 47
            return;
        }
        node = ((CacheHashEntry *)(node->next));
#line 50
    }
}




static inline void release(void *node) {
    List_RemoveIntrusive(&g_resourceRecencyList, ((void *)(node)));
    if ((((CachedResource *)(node)))->flags & 0x1000) {
        List_RemoveIntrusive(&g_resourcesByAddress, ((void *)(node)));
#line 60
    }
    if (g_resourceAllocationCandidate == node) {
        g_resourceAllocationCandidate = 0;
    }
    (((CachedResource *)(node)))->flags = 0;
    ((((void **)(g_resourceFreeNodeStack.value))[g_resourceFreeNodeCount]) = (void *)node);
#line 66
    g_resourceFreeNodeCount += 1;
}

ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference) {
    ResourceLoadRequest *existing;
    CachedResource *node;

    List_RemoveIntrusive(&g_resourceCompletionRequests, request);
    List_PrependIntrusive((char *)&g_resourceCompletionRequests - (((ptrdiff_t)offsetof(struct ResMgr, listBC0)) - ((ptrdiff_t)offsetof(struct ResMgr, listBAC))), request);
    if (((uintptr_t)(request->node))!= 0) {
#line 76
        find(request->key, &existing);
        if (existing != 0) {
            if (existing->priority < request->priority) {
                HashTable_RemoveResourceByKey(existing->key);
                ((((struct CachedResource *)(existing->node))->owner) = (void *)(0));
#line 81
                if (!(((struct CachedResource *)(existing->node))->flags & 0x702)) {
#line 82
                    Heap_FreeAllocation(&g_runtimeHeap, ((struct CachedResource *)(existing->node))->data);
#line 83
                    release(existing->node);
#line 84
                }
                Cache_RecycleLoadRequest(0, existing);
            } else {
                Heap_FreeAllocation(&g_runtimeHeap, ((struct CachedResource *)(request->node))->data);
#line 88
                release(request->node);
#line 89
                Cache_RecycleLoadRequest(0, request);
                return existing;
            }
        }
        HashTable_SetResourceByKey(request->key, request);
        ((((struct CachedResource *)(request->node))->owner) = (request));
#line 95
        if (dropReference != 0) {
            node = ((CachedResource *)(request->node));
#line 97
            if (--node->count == 0) {
                node->flags &= ~0x100;
            }
        }
        return request;
    }
    Cache_RecycleLoadRequest(0, request);
    return 0;
}

#include "renderer/r_queue.h"
#include "UTIL/HEAP.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"


extern void * g_displayListCursor;
extern unsigned char g_resourceCacheFrameStamp[];
#define g_resourceCacheFrameStamp STORAGE_VIEW(g_resourceCacheFrameStamp, struct MemoryUsageStats)
extern Manager g_resourceRequestManager;
static void Cache_DrawBar(s32 left, s32 top, s32 right, s32 bottom, u8 r, u8 g, u8 b) {
    if (top < 0) top = 0;
    if (left < 0) left = 0;
    if (right > left && bottom > top)
        R_QueueFill(((const void *)(g_displayListCursor)), r, g, b, 255, left, top, right, bottom);
}

/* The main heap (its other users declare g_runtimeHeap as a plain byte); its block list is read through this view. */
extern OSMesgQueue g_resourceHeapLockQueue;
static inline struct Heap *mainHeap(void) {
    return &g_runtimeHeap;
}

/* Band edge shades: half (darker) and one and a half (brighter) of a colour channel, clamped to 255. */
#define DARKEN(c) ((s32)((u32)(c) >> 1) < 0x100 ? (s32)((u32)(c) >> 1) : 0xFF)
#define BRIGHTEN(c) ((((c) * 3) >> 1) > 0xFF ? 0xFF : (((c) * 3) >> 1))

static inline void lock(void) {
    s32 counter = g_resourceHeapLockUsers + 1;

    g_resourceHeapLockUsers = counter;
    if (counter != 1) {
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }
}

static inline void unlock(void) {
    s32 counter = g_resourceHeapLockUsers - 1;

    g_resourceHeapLockUsers = counter;
    if (counter != 0) {
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }
}

/* Debug heap map inside a grey frame: the bar is scaled to the heap's extent (bytes from 0x80000000 to its first
 * block plus every block's used and free size); the part below the first block is olive, then each cache entry is a
 * band (yellow, red, blue or green by its flags) with a darker bottom edge, entries outside the locked set in the
 * first pass and locked ones in the second; an entry that is not locked or loading and was unused for 5+ frames
 * also gets a white inset band. Runs under the resource lock. */
void Cache_DrawMemoryUsage(s32 unused, s32 left, s32 top, s32 right, s32 bottom) {
    struct HeapAllocationBlock *span;
    CacheEvictionNode *node;
    u32 total;
    s32 pass;
    s32 select;
    s32 lo;
    s32 hi;
    s32 r;
    s32 g;
    s32 b;
    u8 *base;

    Cache_DrawBar(left, top, right, bottom, 160, 160, 160);
    lock();

    base = (u8 *)mainHeap()->start;
    span = ((struct HeapAllocationBlock *)(mainHeap()->first));
#line 185
    total = (u32)((u8 *)span - base);
#line 186
    for (; span != 0; span = ((struct HeapAllocationBlock *)(span->next))) {
#line 187
        total += span->size + span->free;
    }

    hi = bottom - ((u32)((((u8 *)mainHeap()->first) - base) * (bottom - top)) / total) - 1;
#line 192
    Cache_DrawBar(left, hi, right, bottom + 1, 100, 100, 0);

    for (pass = 0; pass < 2; pass++) {
        for (node = ((CacheEvictionNode *)(g_resourcesByAddress.head)); node != 0; node = ((CacheEvictionNode *)(node->next))) {
#line 196
            if (pass != 0) {
                select = (node->flags & 0x101) == 0x100;
            } else {
                select = (node->flags & 0x101) != 0x100;
            }
            if (select == 0) {
                continue;
            }

            if (node->flags & 1) { r = 255; g = 255; b = 0; }
            else if (node->flags & 0x100) { r = 255; g = 0; b = 0; }
            else if (node->flags & 0x600) { r = 0; g = 0; b = 255; }
            else { r = 0; g = 255; b = 0; }

            hi = bottom - ((u32)(((node->start + node->end) - base) * (bottom - top)) / total) - 1;
            lo = bottom - ((u32)(((node->start - base) - 32) * (bottom - top)) / total) - 1;
            Cache_DrawBar(left, hi, right, lo, r, g, b);
            Cache_DrawBar(left, lo - 1, right, lo, DARKEN(r), DARKEN(g), DARKEN(b));

            if (!(node->flags & 0x702)) {
                r = g = b = 0xFF;
                if ((u32)(g_resourceCacheFrameStamp.value - node->stamp) >= 5U) {
                    Cache_DrawBar(left + 8, hi, right, lo, r, g, b);
                    Cache_DrawBar(left + 8, lo - 1, right, lo, BRIGHTEN(r), BRIGHTEN(g), BRIGHTEN(b));
                }
            }
        }
    }

    unlock();
}
