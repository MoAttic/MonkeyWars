#include "PORT/STORAGE_VIEW.H"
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
#if __SIZEOF_POINTER__ > 4
extern struct { N64cGuestPtr value; } g_resourceFreeNodeStack;
#else
#line 29
#undef g_resourceFreeNodeStack
extern GUEST_PTR_FIELD(void *) g_resourceFreeNodeStack;
#define g_resourceFreeNodeStack STORAGE_VIEW(g_resourceFreeNodeStack, struct { CachedResource **value; })
#endif
#line 30
extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, u32)


extern void Heap_FreeAllocation(void *, void *);
extern void HashTable_SetResourceByKey(s32, ResourceLoadRequest *);

static inline void find(s32 key, ResourceLoadRequest **out) {
#if __SIZEOF_POINTER__ > 4
    CacheHashEntry *node = GUEST_GET(g_resourceHashBuckets, CacheHashEntry *) + (((key << 5) ^ ((u32)key >> 1) ^ ((u32)key >> 9) ^ ((u32)key >> 17)) & g_resourceHashEvenIndexMask);
#else
#line 37
    CacheHashEntry *node = g_resourceHashBuckets + (((key << 5) ^ ((u32)key >> 1) ^ ((u32)key >> 9) ^ ((u32)key >> 17)) & g_resourceHashEvenIndexMask);
#endif

    if (node->key == key) {
#if __SIZEOF_POINTER__ > 4
        *out = GUEST_GET(node->value, ResourceLoadRequest *);
#else
#line 40
        *out = node->value;
#endif
#line 41
        return;
    }
    *out = 0;
    while (node != 0) {
        if (node->key == key) {
#if __SIZEOF_POINTER__ > 4
            *out = GUEST_GET(node->value, ResourceLoadRequest *);
#else
#line 46
            *out = node->value;
#endif
#line 47
            return;
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, CacheHashEntry *);
#else
#line 49
        node = node->next;
#endif
#line 50
    }
}




static inline void release(s32 node) {
#if __SIZEOF_POINTER__ > 4
    List_RemoveIntrusive(&g_resourceRecencyList, GUEST_PTR(node, void *));
    if ((GUEST_PTR(node, CachedResource *))->flags & 0x1000) {
        List_RemoveIntrusive(&((IntrusiveList *)&g_resourceRecencyList)[1], GUEST_PTR(node, void *));
#else
#line 57
    List_RemoveIntrusive(&g_resourceRecencyList, (void *)node);
    if (((CachedResource *)node)->flags & 0x1000) {
        List_RemoveIntrusive(&((IntrusiveList *)&g_resourceRecencyList)[1], (void *)node);
#endif
#line 60
    }
    if (*(&g_resourceRecencyList - 2) == node) {
        *(&g_resourceRecencyList - 2) = 0;
    }
#if __SIZEOF_POINTER__ > 4
    (GUEST_PTR(node, CachedResource *))->flags = 0;
    GUEST_SET_WORD(GUEST_GET(g_resourceFreeNodeStack.value, N64cGuestPtr *)[((struct Pool *)&g_resourceFreeNodeCount)->count], (u32)node);
#else
#line 64
    ((CachedResource *)node)->flags = 0;
    g_resourceFreeNodeStack.value[((struct Pool *)&g_resourceFreeNodeCount)->count] = (CachedResource *)node;
#endif
#line 66
    g_resourceCacheManager.count += 1;
}

ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference) {
    ResourceLoadRequest *existing;
    CachedResource *node;

    List_RemoveIntrusive(&g_resourceCompletionRequests, request);
    List_PrependIntrusive((char *)&g_resourceCompletionRequests - (((char *)&((struct ResMgr *)0)->listBC0 - (char *)0) - ((char *)&((struct ResMgr *)0)->listBAC - (char *)0)), request);
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(request->node)!= 0) {
#else
#line 75
    if (request->node != 0) {
#endif
#line 76
        find(request->key, &existing);
        if (existing != 0) {
            if (existing->priority < request->priority) {
                HashTable_RemoveResourceByKey(existing->key);
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(GUEST_GET(existing->node, struct CachedResource *)->owner, 0);
#else
#line 80
                existing->node->owner = 0;
#endif
#line 81
#if __SIZEOF_POINTER__ > 4
                if (!(GUEST_GET(existing->node, struct CachedResource *)->flags & 0x702)) {
#else
#line 81
                if (!(existing->node->flags & 0x702)) {
#endif
#line 82
#if __SIZEOF_POINTER__ > 4
                    Heap_FreeAllocation(&g_runtimeHeap, GUEST_GET(GUEST_GET(existing->node, struct CachedResource *)->data, void *));
#else
#line 82
                    Heap_FreeAllocation(&g_runtimeHeap, existing->node->data);
#endif
#line 83
#if __SIZEOF_POINTER__ > 4
                    release(((s32)GUEST_GET_WORD(existing->node)));
#else
#line 83
                    release((s32)existing->node);
#endif
#line 84
                }
                Cache_RecycleLoadRequest(0, existing);
            } else {
#if __SIZEOF_POINTER__ > 4
                Heap_FreeAllocation(&g_runtimeHeap, GUEST_GET(GUEST_GET(request->node, struct CachedResource *)->data, void *));
#else
#line 87
                Heap_FreeAllocation(&g_runtimeHeap, request->node->data);
#endif
#line 88
#if __SIZEOF_POINTER__ > 4
                release(((s32)GUEST_GET_WORD(request->node)));
#else
#line 88
                release((s32)request->node);
#endif
#line 89
                Cache_RecycleLoadRequest(0, request);
                return existing;
            }
        }
        HashTable_SetResourceByKey(request->key, request);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(request->node, struct CachedResource *)->owner, request);
#else
#line 94
        request->node->owner = request;
#endif
#line 95
        if (dropReference != 0) {
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(request->node, CachedResource *);
#else
#line 96
            node = request->node;
#endif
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

#include "gbi.h"
#include "UTIL/HEAP.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"


#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 199
extern Gfx *g_displayListCursor;
#endif
extern unsigned char g_resourceCacheFrameStamp[];
#define g_resourceCacheFrameStamp STORAGE_VIEW(g_resourceCacheFrameStamp, struct MemoryUsageStats)
extern Manager g_resourceRequestManager;
extern void Geometry_SetCombineMode(u32);
extern s32 Geometry_SetModePreset(s32);

/* The main heap (its other users declare g_runtimeHeap as a plain byte); its block list is read through this view. */
static inline struct Heap *mainHeap(void) {
    return (struct Heap *)&g_runtimeHeap;
}

/* Band edge shades: half (darker) and one and a half (brighter) of a colour channel, clamped to 255. */
#define DARKEN(c) ((s32)((u32)(c) >> 1) < 0x100 ? (s32)((u32)(c) >> 1) : 0xFF)
#define BRIGHTEN(c) ((((c) * 3) >> 1) > 0xFF ? 0xFF : (((c) * 3) >> 1))

static inline void lock(void) {
    u32 token = __osDisableInt();
    s32 counter = g_resourceHeapLockUsers + 1;

    g_resourceHeapLockUsers = counter;
    if (counter != 1) {
        __osRestoreInt(token);
        osRecvMesg(g_resourceRequestManager.lock, 0, 1);
    } else {
        __osRestoreInt(token);
    }
}

static inline void unlock(void) {
    u32 token = __osDisableInt();
    s32 counter = g_resourceHeapLockUsers - 1;

    g_resourceHeapLockUsers = counter;
    if (counter != 0) {
        __osRestoreInt(token);
        osSendMesg(g_resourceRequestManager.lock, 0, 1);
    } else {
        __osRestoreInt(token);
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
    u32 base;

#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 258
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_1CYCLE);
#else
#line 259
    gDPSetCycleType(g_displayListCursor++, G_CYC_1CYCLE);
#endif
    Geometry_SetCombineMode(25);
    Geometry_SetModePreset(21);
#if __SIZEOF_POINTER__ > 4
    gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0xA0, 0xA0, 0xA0, 0x00);
#else
#line 262
    gDPSetPrimColor(g_displayListCursor++, 0, 0, 0xA0, 0xA0, 0xA0, 0x00);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left - 1, top - 1, right + 1, bottom + 1);
#else
#line 263
    gDPFillRectangle(g_displayListCursor++, left - 1, top - 1, right + 1, bottom + 1);
#endif
    Geometry_SetModePreset(27);
#if __SIZEOF_POINTER__ > 4
    gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0xA0, 0xA0, 0xA0, 0xFF);
#else
#line 265
    gDPSetPrimColor(g_displayListCursor++, 0, 0, 0xA0, 0xA0, 0xA0, 0xFF);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left, top, right, bottom);
#else
#line 266
    gDPFillRectangle(g_displayListCursor++, left, top, right, bottom);
#endif

    lock();

    base = 0x80000000;
#if __SIZEOF_POINTER__ > 4
    span = GUEST_GET(mainHeap()->first, struct HeapAllocationBlock *);
#else
#line 184
    span = mainHeap()->first;
#endif
#line 185
#if __SIZEOF_POINTER__ > 4
    total = GUEST_WORD(u32, span) - base;
#else
#line 185
    total = (u32)span - base;
#endif
#line 186
#if __SIZEOF_POINTER__ > 4
    for (; span != 0; span = GUEST_GET(span->next, struct HeapAllocationBlock *)) {
#else
#line 186
    for (; span != 0; span = span->next) {
#endif
#line 187
        total += span->size + span->free;
    }

#if __SIZEOF_POINTER__ > 4
    gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0x64, 0x64, 0x00, 0xFF);
#else
#line 190
    gDPSetPrimColor(g_displayListCursor++, 0, 0, 0x64, 0x64, 0x00, 0xFF);
#endif
#if __SIZEOF_POINTER__ > 4
    hi = bottom - ((u32)((((u32)GUEST_GET_WORD(mainHeap()->first)) - base) * (bottom - top)) / total) - 1;
#else
#line 191
    hi = bottom - ((u32)(((u32)mainHeap()->first - base) * (bottom - top)) / total) - 1;
#endif
#line 192
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left, hi, right, bottom + 1);
#else
#line 192
    gDPFillRectangle(g_displayListCursor++, left, hi, right, bottom + 1);
#endif

    for (pass = 0; pass < 2; pass++) {
#if __SIZEOF_POINTER__ > 4
        for (node = GUEST_GET(g_resourcesByAddress.head, CacheEvictionNode *); node != 0; node = GUEST_GET(node->next, CacheEvictionNode *)) {
#else
#line 195
        for (node = g_resourcesByAddress.head; node != 0; node = node->next) {
#endif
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

#if __SIZEOF_POINTER__ > 4
            gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, r, g, b, 0xFF);
#else
#line 210
            gDPSetPrimColor(g_displayListCursor++, 0, 0, r, g, b, 0xFF);
#endif
            hi = bottom - ((u32)(((node->start + node->end) - base) * (bottom - top)) / total) - 1;
            lo = bottom - ((u32)(((node->start - base) - 32) * (bottom - top)) / total) - 1;
            if (hi < lo) {
#if __SIZEOF_POINTER__ > 4
                gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left, hi, right, lo);
#else
#line 214
                gDPFillRectangle(g_displayListCursor++, left, hi, right, lo);
#endif
            }
#if __SIZEOF_POINTER__ > 4
            gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, DARKEN(r), DARKEN(g), DARKEN(b), 0xFF);
#else
#line 216
            gDPSetPrimColor(g_displayListCursor++, 0, 0, DARKEN(r), DARKEN(g), DARKEN(b), 0xFF);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left, lo - 1, right, lo);
#else
#line 217
            gDPFillRectangle(g_displayListCursor++, left, lo - 1, right, lo);
#endif

            if (!(node->flags & 0x702)) {
                r = g = b = 0xFF;
                if ((u32)(g_resourceCacheFrameStamp.value - node->stamp) >= 5U) {
#if __SIZEOF_POINTER__ > 4
                gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, r, g, b, 255);
#else
#line 222
                gDPSetPrimColor(g_displayListCursor++, 0, 0, r, g, b, 255);
#endif
                if (hi < lo) {
#if __SIZEOF_POINTER__ > 4
                    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left + 8, hi, right, lo);
#else
#line 224
                    gDPFillRectangle(g_displayListCursor++, left + 8, hi, right, lo);
#endif
                }
#if __SIZEOF_POINTER__ > 4
                gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, BRIGHTEN(r), BRIGHTEN(g), BRIGHTEN(b), 255);
#else
#line 226
                gDPSetPrimColor(g_displayListCursor++, 0, 0, BRIGHTEN(r), BRIGHTEN(g), BRIGHTEN(b), 255);
#endif
#if __SIZEOF_POINTER__ > 4
                gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), left + 8, lo - 1, right, lo);
#else
#line 227
                gDPFillRectangle(g_displayListCursor++, left + 8, lo - 1, right, lo);
#endif
                }
            }
        }
    }

    unlock();
}
