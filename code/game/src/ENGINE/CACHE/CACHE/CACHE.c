#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "TYPES.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "COMMON/MANAGER.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "PORT/SCENE_ASSETS.H"

/* 802508E0_10.CPP */
extern struct Manager g_resourceRequestManager;
#define g_resourceRequestManager STORAGE_VIEW(g_resourceRequestManager, s32)
void Cache_SendCompletionMessage(s32 unusedCache, s32 message)
{
#if __SIZEOF_POINTER__ > 4
  osSendMesg(&g_resourceRequestManager, (OSMesg)message, 1);
#else
#line 17
  osSendMesg(&g_resourceRequestManager, GUEST_PTR(message, void *), 1);
#endif
#line 18
}

/* 802508E0_11.CPP */
extern void Cache_DetachResourceRequest(void *unused0, void *resourceCacheEntry);

extern void Heap_FreeAllocation(void *arena, void *dataToFree);
#line 30

extern void Cache_ReleasePendingResourceEntry(s32 unused0, s32 entryAddress);

extern s32 g_resourceRecencyList;

extern unsigned char g_resourceCacheFrameStamp[];
#define g_resourceCacheFrameStamp STORAGE_VIEW(g_resourceCacheFrameStamp, s32)

extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, s32)

extern GUEST_FIELD(void *) g_resourceHashBuckets;

extern void List_MoveIntrusiveToHead(void *, s32);

extern void Cache_ReleaseResourceCompletely(void *, void *);

extern const unsigned char s_headerText[7];
#define s_headerText STORAGE_VIEW(s_headerText, char)

/* Allocates a four-byte probe from Cache_RequestResource to read a count, frees it under the g_resourceHeapLockUsers lock, then allocates count*4+15 rounded to eight bytes and stores its first word through handle, returning the allocation. Adapted from Cache_RequestWordCountedResource with the null checks removed, tag 0x1B and flag 1 passed as the fifth and ninth arguments, and the constant 1 held in a local changed. */

extern s32 SetN64_LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);

void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle, struct CacheResourceBlockView *replacement) {
    extern OSMesgQueue g_resourceHeapLockQueue;
    s32 counter;
    s32 counter2;
    s32 count;
    struct CacheResourceBlockView *node;
    u32 token;
    u32 token2;

    token = __osDisableInt();
    counter = g_resourceHeapLockUsers + 1;
    g_resourceHeapLockUsers = counter;
    if (counter != 1) {
        __osRestoreInt(token);
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
        __osRestoreInt(token);
    }

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(*(N64cGuestPtr *)handle, struct CacheResourceBlockView *);
#else
#line 65
    node = *handle;
#endif
    node->fourth &= ~2;
    if (node->third != 0) {
    loop_1:
        do {
            count = node->third - 1;
            node->third = count;
            if (count != 0) {
                goto loop_1;
            }
            node->fourth &= ~0x100;
        } while (node->third != 0);
    }
    if (!(node->fourth & 0x702)) {
        Cache_DetachResourceRequest(0, node);
#if __SIZEOF_POINTER__ > 4
        if (!n64c_scene_node_release_word((u32)node->first)) {
            Heap_FreeAllocation(&g_runtimeHeap, GUEST_PTR(node->first, void *));
        }
        Cache_ReleasePendingResourceEntry(0, GUEST_WORD(s32, node));
#else
#line 79
        Heap_FreeAllocation(&g_runtimeHeap, GUEST_PTR(node->first, void *));
        Cache_ReleasePendingResourceEntry(0, GUEST_WORD(int, node));
#endif
#line 81
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(*(N64cGuestPtr *)handle, replacement);
#else
#line 82
    *handle = replacement;
#endif

    token2 = __osDisableInt();
    counter2 = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = counter2;
    if (counter2 != 0) {
        __osRestoreInt(token2);
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
        return;
    }
    __osRestoreInt(token2);
}

void Cache_ReplaceResourcePairFirst(s32 unusedCache, ResourceNodePair *resourcePair, CacheResourceNode *replacementResource) {
    extern OSMesgQueue g_resourceHeapLockQueue;
    s32 lockClaimCount;
    s32 lockReleaseCount;
    u32 mask;
    u32 releaseInterruptMask;
    ResourceNodePair *pairToUpdate;
    CacheResourceNode *newFirstResource;
    CacheResourceNode *node;

    pairToUpdate = resourcePair;
    newFirstResource = replacementResource;
    mask = __osDisableInt();
    lockClaimCount = g_resourceHeapLockUsers + 1;
    g_resourceHeapLockUsers = lockClaimCount;
    if (lockClaimCount != 1) {
        __osRestoreInt(mask);
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
        __osRestoreInt(mask);
    }

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(pairToUpdate->first, CacheResourceNode *);
#else
#line 117
    node = pairToUpdate->first;
#endif
#line 118
    if (node != 0) {
        node->references -= 1;
        if (node->references == 0) {
            node->flags &= ~0x100;
        }
    }
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(pairToUpdate->second, CacheResourceNode *);
#else
#line 124
    node = pairToUpdate->second;
#endif
#line 125
    if (node != 0) {
        node->references -= 1;
        if (node->references == 0) {
            node->flags &= ~0x100;
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(pairToUpdate->first, newFirstResource);
#else
#line 131
    pairToUpdate->first = newFirstResource;
#endif
#line 132

    releaseInterruptMask = __osDisableInt();
    lockReleaseCount = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = lockReleaseCount;
    if (lockReleaseCount != 0) {
        __osRestoreInt(releaseInterruptMask);
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
        return;
    }
    __osRestoreInt(releaseInterruptMask);
}

void Cache_TouchResourceByKey(s32 unusedCache, s32 resourceKey) {
    extern OSMesgQueue g_resourceHeapLockQueue;
    s32 lockClaimCount;
    s32 lockReleaseCount;
    u32 mask;
    u32 releaseInterruptMask;
    HashNode *node;
    void *value;
    void **out;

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
    node = GUEST_PTR(((s32)g_resourceHashBuckets +
        ((((resourceKey << 5) ^ ((u32)resourceKey >> 1) ^ ((u32)resourceKey >> 9) ^
           ((u32)resourceKey >> 17)) & g_resourceHashEvenIndexMask) * 16)), HashNode *);
#else
#line 165
    node = (HashNode *)((s32)g_resourceHashBuckets +
        ((((resourceKey << 5) ^ ((u32)resourceKey >> 1) ^ ((u32)resourceKey >> 9) ^
           ((u32)resourceKey >> 17)) & g_resourceHashEvenIndexMask) * 16));
#endif
#line 168
    if (node->key != resourceKey) {
        goto not_initial;
    }
#if __SIZEOF_POINTER__ > 4
    value = GUEST_GET(node->value, void *);
#else
#line 171
    value = node->value;
#endif
#line 172
    goto found;
loop_found:
#if __SIZEOF_POINTER__ > 4
    *out = GUEST_GET(node->value, void *);
#else
#line 174
    *out = node->value;
#endif
#line 175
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
#line 185
    node = node->next;
#endif
#line 186
    if (node != 0) {
        goto loop;
    }
found:

    if (value != 0) {
#if __SIZEOF_POINTER__ > 4
        void *object = GUEST_GET(*(N64cGuestPtr *)value, void *);
#else
#line 191
        void *object = *(void **)value;
#endif
        ((CachedResource *)object)->stamp = g_resourceCacheFrameStamp;
#if __SIZEOF_POINTER__ > 4
        List_MoveIntrusiveToHead(&g_resourceRecencyList, GUEST_WORD(s32, object));
#else
#line 194
        List_MoveIntrusiveToHead(&g_resourceRecencyList, GUEST_WORD(int, object));
#endif
#line 195
    }

    releaseInterruptMask = __osDisableInt();
    lockReleaseCount = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = lockReleaseCount;
    if (lockReleaseCount != 0) {
        __osRestoreInt(releaseInterruptMask);
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
        return;
    }
    __osRestoreInt(releaseInterruptMask);
}

void **Cache_RequestWordCountedResource(s32 unusedCache, void **resourceHandle, s32 resourceKey, void *loadTag, s32 direct) {
    extern OSMesgQueue g_resourceHeapLockQueue;
    void **resource;
    s32 size;
    s32 counter;
    s32 counter2;
    u32 token;
    u32 token2;

    resource = Cache_RequestResource(0, resourceKey, resourceKey, 4, 0, 0, 0, &s_headerText, direct);
    if (resource != 0) {
#if __SIZEOF_POINTER__ > 4
        size = *(s32 *)GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 270
        size = **(s32 **)resource;
#endif
#line 271
        token = __osDisableInt();
        counter = g_resourceHeapLockUsers + 1;
        g_resourceHeapLockUsers = counter;
        if (counter != 1) {
            __osRestoreInt(token);
            osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
        } else {
            __osRestoreInt(token);
        }
        Cache_ReleaseResourceCompletely(0, resource);
        token2 = __osDisableInt();
        counter2 = g_resourceHeapLockUsers - 1;
        g_resourceHeapLockUsers = counter2;
        if (counter2 != 0) {
            __osRestoreInt(token2);
            osSendMesg(&g_resourceHeapLockQueue, 0, 1);
        } else {
            __osRestoreInt(token2);
        }
        resource = Cache_RequestResource(0, resourceKey, resourceKey, ((size * 4) + 15) & ~7,
                                 0, 0, 0, loadTag, direct);
        if (resource != 0) {
#if __SIZEOF_POINTER__ > 4
            *resourceHandle = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 293
            *resourceHandle = *resource;
#endif
#line 294
            return resource;
        }
    }
    return 0;
}

s32 Cache_RequestWordCountedResourcePinned(s32 unusedCache, void **handle, s32 resourceKey, void *loadTag) {
    extern OSMesgQueue g_resourceHeapLockQueue;
    void **resource;
    s32 size;
    s32 counter;
    s32 counter2;
    u32 token;
    u32 token2;
    s32 one = 1;

    resource = Cache_RequestResource(0, resourceKey, resourceKey, 4, 27, 0, 0, &s_headerText, one);
#if __SIZEOF_POINTER__ > 4
    size = *(s32 *)GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 311
    size = **(s32 **)resource;
#endif
#line 312
    token = __osDisableInt();
    counter = g_resourceHeapLockUsers + one;
    g_resourceHeapLockUsers = counter;
    if (counter != one) {
        __osRestoreInt(token);
        osRecvMesg(&g_resourceHeapLockQueue, 0, one);
    } else {
        __osRestoreInt(token);
    }
    Cache_ReleaseResourceCompletely(0, resource);
    token2 = __osDisableInt();
    counter2 = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = counter2;
    if (counter2 != 0) {
        __osRestoreInt(token2);
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
        __osRestoreInt(token2);
    }
    resource = Cache_RequestResource(0, resourceKey, resourceKey, ((size * 4) + 15) & ~7, 27, 0, 0, loadTag, 1);
#if __SIZEOF_POINTER__ > 4
    *handle = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 332
    *handle = *resource;
#endif
#line 333
#if __SIZEOF_POINTER__ > 4
    return GUEST_WORD(s32, resource);
#else
#line 282
    return (s32)resource;
#endif
#line 283
}

void **Cache_RequestPackSection(s32 unusedCache, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag) {
    s32 sectionByteCount;
    s32 sectionSource;

    sectionSource = SetN64_LocatePackSection(handle, resourceKey, sectionSelector, &sectionByteCount);
#if __SIZEOF_POINTER__ > 4
    return (void **)Cache_RequestResource(0, sectionSource, sectionSource, sectionByteCount, 27, GUEST_WORD(s32, world), resourceTag, loadTag, 1);
#else
#line 290
    return (void **)Cache_RequestResource(0, sectionSource, sectionSource, sectionByteCount, 27, GUEST_WORD(int, world), resourceTag, loadTag, 1);
#endif
#line 291
}

#if __SIZEOF_POINTER__ > 4
extern void *Cache_AcquireResourceNodeWithEviction(s32, s32);

/* The request of a section of a level pack on 64 bit. It takes the guest heap block of the 32 bit build, through the same guest request, so every later
 * heap block lands at the same address on both builds (the lockstep gate holds the two to one guest heap). A section served from the native heap
 * (shim/assets/scene_assets.c) left no guest block and shifted every block after it, so it is not used here. */
void **Cache_RequestLevelSection(void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag) {
    return Cache_RequestPackSection(0, handle, sectionSelector, resourceKey, world, resourceTag, loadTag);
}
#endif
