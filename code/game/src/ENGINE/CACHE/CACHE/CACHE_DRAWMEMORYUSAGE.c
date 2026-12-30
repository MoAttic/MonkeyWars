#include "ENGINE/CACHE/CACHE/CACHE_DRAWMEMORYUSAGE.H"
extern void *g_resourceAllocationCandidate;
#include <stddef.h>
#include <stdint.h>
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include <stddef.h>
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
#include "include_asm.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/MANAGER.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "TYPES.H"
#include "COMMON/EXTERNS.H"
#include "ENGINE/CACHE_HASHTABLE.H"
#include "TYPES.H"
#include "TEXTURE/CACHE_RECYCLELOADREQUEST.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"

/* Finishes a load request: moves it from g_resourceCompletionRequests to the head of g_resourcePendingRequests and, when its node is set, looks its key up in the request hash table; an existing request with lower priority is removed from the table and finished, releasing its node's data and node when nothing else holds them, while an existing request with at least the same priority wins and this request's node is released and the request finished, returning the existing one; otherwise, or after replacing, the request is inserted, owns its node and optionally drops the node's pending reference. The hash lookup and node release are the inline forms of Cache_RetainResourceByKey's lookup and Cache_ReleasePendingResourceEntry. */


extern struct { void *value; } g_resourceFreeNodeStack;
#line 30


extern void HashTable_SetResourceByKey(s32, ResourceLoadRequest *);

static inline void find(s32 key, ResourceLoadRequest **out) {
    CacheHashEntry *node = ((CacheHashEntry *)(g_resourceHashBuckets)) + ((((u32)key << 5U) ^ ((u32)key >> 1U) ^ ((u32)key >> 9U) ^ ((u32)key >> 17U)) & g_resourceHashEvenIndexMask);

    if (node->key == (u32)key) {
        *out = ((ResourceLoadRequest *)(node->value));
#line 41
        return;
    }
    *out = 0;
    while (node != 0) {
        if (node->key == (u32)key) {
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
    if ((u32)(((CachedResource *)(node)))->flags & 0x1000U) {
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
    (void)unused;
    ResourceLoadRequest *existing;
    CachedResource *node;

    List_RemoveIntrusive(&g_resourceCompletionRequests, request);
    List_PrependIntrusive(&g_resourcePendingRequests, request);
    if (((uintptr_t)(request->node))!= 0) {
#line 76
        find(request->key, &existing);
        if (existing != 0) {
            if (existing->priority < request->priority) {
                HashTable_RemoveResourceByKey(existing->key);
                ((((struct CachedResource *)(existing->node))->owner) = (void *)(0));
#line 81
                if (!((u32)((struct CachedResource *)(existing->node))->flags & 0x702U)) {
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
                node->flags = (s32)((u32)node->flags & ~0x100U);
            }
        }
        return request;
    }
    Cache_RecycleLoadRequest(0, request);
    return 0;
}

#include "renderer/r_hud.h"
#include "PORT/GAME_FAIL.H"
#include "motech/status.h"
#include "UTIL/HEAP.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"


extern Manager g_resourceRequestManager;
static void Cache_DrawBar(s32 left, s32 top, s32 right, s32 bottom, u8 r, u8 g, u8 b) {
    if (top < 0) top = 0;
    if (left < 0) left = 0;
    if (right > left && bottom > top) {
        const uint8_t rgba[4] = {r, g, b, 255};
        const int status = R_HudFill((float)left, (float)top, (float)right, (float)bottom, rgba);
        if (status != MOTECH_OK) {
            G_Fatal("memory usage bar fill failed with status %d", status);
        }
    }
}

/* The main heap (its other users declare g_runtimeHeap as a plain byte); its block list is read through this view. */
static inline struct Heap *mainHeap(void) {
    return &g_runtimeHeap;
}

/* Band edge shade: half of a colour channel. */
static u8 darken(u8 channel) {
    return (u8)((u32)channel >> 1U);
}

/* The screen row of a heap offset, measured up from the bottom of the bar, which spans total bytes over height rows.
 * The product is taken in 64 bits: a heap of some megabytes times a tall screen passes 32. */
static s32 bar_row(s32 bottom, s32 height, int64_t offset, u32 total) {
    return (s32)(bottom - (offset * height) / (int64_t)total - 1);
}

/* Debug heap map inside a grey frame: the bar is scaled to the heap's extent (bytes from 0x80000000 to its first
 * block plus every block's used and free size); the part below the first block is olive, then each cache entry is a
 * band (yellow, red, blue or green by its flags) with a darker bottom edge, entries outside the locked set in the
 * first pass and locked ones in the second; an entry that is not locked or loading and was unused for 5+ frames
 * also gets a white inset band. Runs under the resource lock. */
void Cache_DrawMemoryUsage(s32 unused, s32 left, s32 top, s32 right, s32 bottom) {
    (void)unused;
    HeapArenaBlock *span;
    CacheEvictionNode *node;
    u32 total;
    s32 pass;
    s32 select;
    s32 lo;
    s32 hi;
    u8 r;
    u8 g;
    u8 b;
    u8 *base;

    Cache_DrawBar(left, top, right, bottom, 160, 160, 160);

    base = (u8 *)mainHeap()->start;
    span = (HeapArenaBlock *)mainHeap()->first;
    /* A heap that was never set up has no blocks to draw. */
    if (base == NULL || span == NULL) {
        return;
    }
    total = (u32)((u8 *)span - base);
    for (; span != 0; span = (HeapArenaBlock *)span->next_phys) {
        total += (u32)span->offset + (u32)span->size;
    }
    if (total == 0U) {
        return;
    }

    hi = bar_row(bottom, bottom - top, (u8 *)mainHeap()->first - base, total);
    Cache_DrawBar(left, hi, right, bottom + 1, 100, 100, 0);

    for (pass = 0; pass < 2; pass++) {
        for (node = ((CacheEvictionNode *)(g_resourcesByAddress.head)); node != 0; node = ((CacheEvictionNode *)(node->next))) {
#line 196
            if (pass != 0) {
                select = (node->flags & 0x101U) == 0x100U;
            } else {
                select = (node->flags & 0x101U) != 0x100U;
            }
            if (select == 0) {
                continue;
            }

            if (node->flags & 1U) { r = 255; g = 255; b = 0; }
            else if (node->flags & 0x100U) { r = 255; g = 0; b = 0; }
            else if (node->flags & 0x600U) { r = 0; g = 0; b = 255; }
            else { r = 0; g = 255; b = 0; }

            hi = bar_row(bottom, bottom - top, (node->start + node->end) - base, total);
            lo = bar_row(bottom, bottom - top, (node->start - base) - 32, total);
            Cache_DrawBar(left, hi, right, lo, r, g, b);
            Cache_DrawBar(left, lo - 1, right, lo, darken(r), darken(g), darken(b));

            /* A white inset band marks a long unused entry. Its edge stays white, the brightest a channel goes. */
            if (!(node->flags & 0x702U) && (u32)(g_resourceActivityState.count - node->stamp) >= 5U) {
                Cache_DrawBar(left + 8, hi, right, lo, 0xFF, 0xFF, 0xFF);
                Cache_DrawBar(left + 8, lo - 1, right, lo, 0xFF, 0xFF, 0xFF);
            }
        }
    }

}
