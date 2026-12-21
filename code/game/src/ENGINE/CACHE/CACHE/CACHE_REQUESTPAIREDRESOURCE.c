#include "PORT/STORAGE_VIEW.H"
#include "COMMON/MANAGER.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/S1.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "PORT/LOAD_SOURCE.H"
#include "TYPES.H"
#include "TEXTURE/CACHE_RECYCLELOADREQUEST.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"











extern s32 g_resourceRecencyList;

extern unsigned char g_resourceCacheFrameStamp[];
#define g_resourceCacheFrameStamp STORAGE_VIEW(g_resourceCacheFrameStamp, s32)

extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, s32)

extern void * g_resourceHashBuckets;




extern ResourceLoadRequest *Cache_AcquireLoadRequestWithEviction(s32, s32);


extern ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference);

static inline void addref(CachedResource *node) {
    node->count += 1;
    node->flags |= 0x100;
}

static inline void stamp(CachedResource *node) {
    node->stamp = g_resourceCacheFrameStamp;
    List_MoveIntrusiveToHead(&g_resourceRecencyList, node);
#line 66
}

static inline void unref(CachedResource *node) {
    if (--node->count == 0) {
        node->flags &= ~0x100;
    }
}

extern void Cache_DetachResourceRequest(void *unused0, void *resourceCacheEntry);
extern void Cache_ReleasePendingResourceEntry(s32 unused0, void *entryAddress);

/**
 * Requests a pair of nodes that belong together, such as a model and its lit geometry. A known key returns the node at
 * once. A new key runs its decoder on the caller when async is non zero, or queues it for Cache_PumpLoads.
 * @param unused Unused cache argument kept for the call shape.
 * @param key Resource key.
 * @param first First node of the pair.
 * @param second Second node of the pair.
 * @param mode Request mode flags.
 * @param owner Decoder context.
 * @param tag Decoder function.
 * @param spare Spare tag, never read.
 * @param async Non zero to decode on the caller.
 * @return The resolved node, or null while the decode is queued.
 */

CachedResource *Cache_RequestPairedResource(s32 unused, s32 key, CachedResource *first, CachedResource *second, s32 mode, void *owner,
                    void *tag, void *spare, s32 async) {
    extern Manager g_resourceRequestManager;
extern OSMesgQueue g_resourceHeapLockQueue;
    ResourceHashEntry *node;
    ResourceLoadRequest *found;
    ResourceLoadRequest **out;
    ResourceLoadRequest *scan;
    s32 busy;


    out = &found;
    node = (ResourceHashEntry *)g_resourceHashBuckets + (((((u32)key << 5) ^ ((u32)key >> 1) ^ ((u32)key >> 9) ^ ((u32)key >> 17))) & g_resourceHashEvenIndexMask);
#line 165
    if (node->key != key) {
        goto not_initial;
    }
    found = ((ResourceLoadRequest *)(node->value));
#line 169
    goto done;
loop_found:
    *out = ((ResourceLoadRequest *)(node->value));
#line 172
    goto done;
not_initial:
    found = 0;
    if (node == 0) {
        goto done;
    }
loop:
    if (node->key == key) {
        goto loop_found;
    }
    node = ((ResourceHashEntry *)(node->next));
#line 183
    if (node != 0) {
        goto loop;
    }
done:

    busy = 0;
    if (found != 0) {
        addref(((CachedResource *)(found->node)));
#line 191
        stamp(((CachedResource *)(found->node)));
#line 192
        return ((CachedResource *)(found->node));
#line 194
    }

    async |= g_resourceRequestManager.mask;
    scan = ((ResourceLoadRequest *)(g_resourceCompletionRequests.head));
#line 198
    while (scan != 0) {
        if (scan->key == key) {
            busy = 1;
            break;
        }
        scan = ((ResourceLoadRequest *)(scan->next));
#line 204
    }
    if (busy == 0) {
        found = Cache_AcquireLoadRequestWithEviction(0, mode);
        if (found != 0) {
            found->key = key;
            found->priority = 0;
            found->owner = (uintptr_t)owner;
#line 211
            ((found->tag) = (tag));
#line 212
            found->mode = mode;
            ((found->node) = (first));
#line 214
            ((found->extra) = (second));
#line 215

            if (first != 0) {
                addref(first);
            }
            if (second != 0) {
                addref(second);
            }

            List_RemoveIntrusive(&g_resourcePendingRequests, found);
            List_AppendIntrusive(&g_resourceCompletionRequests, found);

            if (async != 0) {
                found->flags &= ~0xE;
                Cache_RunDecoder(found);
                found = Cache_FinalizeResourceLoad(0, found, 0);
                if (found != 0) {
                    return ((CachedResource *)(found->node));
                }
                return 0;
            }

            found->flags |= 8;
            Cache_PostCompletion((uintptr_t)found);
            return 0;
        }
    }
    return 0;
}
