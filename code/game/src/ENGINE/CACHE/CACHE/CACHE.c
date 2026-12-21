#include "PORT/STORAGE_VIEW.H"
#include "SYSTEM/LIST.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "TYPES.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "COMMON/MANAGER.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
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
  osSendMesg(&g_resourceRequestManager, (OSMesg)message, 1);
#line 18
}

/* 802508E0_11.CPP */
extern void Cache_DetachResourceRequest(void *unused0, void *resourceCacheEntry);

#line 30

extern void Cache_ReleasePendingResourceEntry(s32 unused0, void *entryAddress);

extern s32 g_resourceRecencyList;

extern unsigned char g_resourceCacheFrameStamp[];
#define g_resourceCacheFrameStamp STORAGE_VIEW(g_resourceCacheFrameStamp, s32)

extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, s32)

extern void * g_resourceHashBuckets;


extern void Cache_ReleaseResourceCompletely(void *, void *);

extern const unsigned char s_headerText[7];
#define s_headerText STORAGE_VIEW(s_headerText, char)

/* Allocates a four-byte probe from Cache_RequestResource to read a count, frees it under the g_resourceHeapLockUsers lock, then allocates count*4+15 rounded to eight bytes and stores its first word through handle, returning the allocation. Adapted from Cache_RequestWordCountedResource with the null checks removed, tag 0x1B and flag 1 passed as the fifth and ninth arguments, and the constant 1 held in a local changed. */

extern s32 LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);

void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle, struct CacheResourceBlockView *replacement) {
    extern OSMesgQueue g_resourceHeapLockQueue;
    s32 counter;
    s32 counter2;
    s32 count;
    struct CacheResourceBlockView *node;

    counter = g_resourceHeapLockUsers + 1;
    g_resourceHeapLockUsers = counter;
    if (counter != 1) {
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }

    node = ((struct CacheResourceBlockView *)(*(void **)handle));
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
        if (!pack_scene_node_release_word((uintptr_t)node->data)) {
            Heap_FreeAllocation(&g_runtimeHeap, node->data);
        }
        Cache_ReleasePendingResourceEntry(0, node);
#line 81
    }
    ((*(void **)handle) = (replacement));

    counter2 = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = counter2;
    if (counter2 != 0) {
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
        return;
    }
}

void Cache_ReplaceResourcePairFirst(s32 unusedCache, ResourceNodePair *resourcePair, CacheResourceNode *replacementResource) {
    extern OSMesgQueue g_resourceHeapLockQueue;
    s32 lockClaimCount;
    s32 lockReleaseCount;
    ResourceNodePair *pairToUpdate;
    CacheResourceNode *newFirstResource;
    CacheResourceNode *node;

    pairToUpdate = resourcePair;
    newFirstResource = replacementResource;
    lockClaimCount = g_resourceHeapLockUsers + 1;
    g_resourceHeapLockUsers = lockClaimCount;
    if (lockClaimCount != 1) {
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }

    node = ((CacheResourceNode *)(pairToUpdate->first));
#line 118
    if (node != 0) {
        node->references -= 1;
        if (node->references == 0) {
            node->flags &= ~0x100;
        }
    }
    node = ((CacheResourceNode *)(pairToUpdate->second));
#line 125
    if (node != 0) {
        node->references -= 1;
        if (node->references == 0) {
            node->flags &= ~0x100;
        }
    }
    ((pairToUpdate->first) = (newFirstResource));
#line 132

    lockReleaseCount = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = lockReleaseCount;
    if (lockReleaseCount != 0) {
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
        return;
    }
}

void Cache_TouchResourceByKey(s32 unusedCache, s32 resourceKey) {
    extern OSMesgQueue g_resourceHeapLockQueue;
    s32 lockClaimCount;
    s32 lockReleaseCount;
    HashNode *node;
    void *value;
    void **out;

    lockClaimCount = g_resourceHeapLockUsers + 1;
    g_resourceHeapLockUsers = lockClaimCount;
    if (lockClaimCount != 1) {
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }

    out = &value;
    node = (HashNode *)g_resourceHashBuckets + (((((u32)resourceKey << 5) ^ ((u32)resourceKey >> 1) ^ ((u32)resourceKey >> 9) ^ ((u32)resourceKey >> 17))) & g_resourceHashEvenIndexMask);
#line 168
    if (node->key != resourceKey) {
        goto not_initial;
    }
    value = ((void *)(node->value));
#line 172
    goto found;
loop_found:
    *out = ((void *)(node->value));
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
    node = ((HashNode *)(node->next));
#line 186
    if (node != 0) {
        goto loop;
    }
found:

    if (value != 0) {
        void *object = ((void *)(*(void **)value));
        ((CachedResource *)object)->stamp = g_resourceCacheFrameStamp;
        List_MoveIntrusiveToHead(&g_resourceRecencyList, object);
#line 195
    }

    lockReleaseCount = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = lockReleaseCount;
    if (lockReleaseCount != 0) {
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
        return;
    }
}

extern struct CartridgeReadWorker g_cartridgeReadWorker;
extern void Cartridge_ReadChunksAndWait(struct CartridgeReadWorker *, u32, s32, void *);

void **Cache_RequestWordCountedResource(s32 unusedCache, void **resourceHandle, s32 resourceKey, void *loadTag, s32 direct) {
    extern OSMesgQueue g_resourceHeapLockQueue;
    void **resource;
    s32 size;
    s32 counter;
    s32 counter2;

    /* A native step reads the count synchronously. A separate cached probe competes
       with the full resource for the same key when the decoder restarts. */
    if (Sys_TaskActive()) {
        Cartridge_ReadChunksAndWait(&g_cartridgeReadWorker, resourceKey, sizeof(size), &size);
    } else {
        resource = Cache_RequestResource(0, resourceKey, resourceKey, 4, 0, 0, 0, &s_headerText, direct);
        if (resource == 0) return 0;
        size = *(s32 *)((void *)(*(void * *)resource));
#line 271
        counter = g_resourceHeapLockUsers + 1;
        g_resourceHeapLockUsers = counter;
        if (counter != 1) {
            osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
        } else {
        }
        Cache_ReleaseResourceCompletely(0, resource);
        counter2 = g_resourceHeapLockUsers - 1;
        g_resourceHeapLockUsers = counter2;
        if (counter2 != 0) {
            osSendMesg(&g_resourceHeapLockQueue, 0, 1);
        } else {
        }
    }
    resource = Cache_RequestResource(0, resourceKey, resourceKey, ((size * 4) + 15) & ~7,
                             0, 0, 0, loadTag, direct);
    if (resource != 0) {
        *resourceHandle = ((void *)(*(void * *)resource));
#line 294
        return resource;
    }
    return 0;
}

void *Cache_RequestWordCountedResourcePinned(s32 unusedCache, void **handle, s32 resourceKey, void *loadTag) {
    extern OSMesgQueue g_resourceHeapLockQueue;
    void **resource;
    s32 size;
    s32 counter;
    s32 counter2;
    s32 one = 1;

    resource = Cache_RequestResource(0, resourceKey, resourceKey, 4, 27, 0, 0, &s_headerText, one);
    size = *(s32 *)((void *)(*(void **)resource));
#line 312
    counter = g_resourceHeapLockUsers + one;
    g_resourceHeapLockUsers = counter;
    if (counter != one) {
        osRecvMesg(&g_resourceHeapLockQueue, 0, one);
    } else {
    }
    Cache_ReleaseResourceCompletely(0, resource);
    counter2 = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = counter2;
    if (counter2 != 0) {
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
    } else {
    }
    resource = Cache_RequestResource(0, resourceKey, resourceKey, ((size * 4) + 15) & ~7, 27, 0, 0, loadTag, 1);
    *handle = ((void *)(*(void **)resource));
#line 333
    return resource;
#line 283
}

void **Cache_RequestPackSection(s32 unusedCache, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag) {
    s32 sectionByteCount;
    s32 sectionSource;

    sectionSource = LocatePackSection(handle, resourceKey, sectionSelector, &sectionByteCount);
    return (void **)Cache_RequestResource(0, sectionSource, sectionSource, sectionByteCount, 27, (uintptr_t)world, resourceTag, loadTag, 1);
#line 291
}

extern void *Cache_AcquireResourceNodeWithEviction(s32, s32);

/* The request of a section of a level pack on 64 bit. It takes the guest heap block of the 32 bit build, through the same guest request, so every later
 * heap block lands at the same address on both builds (the lockstep gate holds the two to one guest heap). A section served from the native heap
 * (code/assets/scene_assets.c) left no guest block and shifted every block after it, so it is not used here. */
void **Cache_RequestLevelSection(void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag) {
    return Cache_RequestPackSection(0, handle, sectionSelector, resourceKey, world, resourceTag, loadTag);
}
