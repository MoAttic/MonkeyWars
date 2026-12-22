#include "PORT/STORAGE_VIEW.H"
#include "SYSTEM/LIST.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "TYPES.H"
#include "TYPES.H"
#include "COMMON/MANAGER.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "PORT/LOAD_SOURCE.H"
#include "PORT/GAME_FAIL.H"

/* Locates one section inside a pack directory held in memory (GAMEFLOW.c). */
extern s32 LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);

/**
 * Queues the release of one frame slot for the simulation thread.
 * @param unusedCache Unused cache argument kept for the call shape.
 * @param message Frame slot number to release.
 */
void Cache_SendCompletionMessage(s32 unusedCache, s32 message)
{
  (void)unusedCache;
  Cache_PostCompletion((uintptr_t)message);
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


/**
 * Replaces the node a handle holds and frees the old node once nothing references it.
 * @param unused Unused cache argument kept for the call shape.
 * @param handle Handle that holds the node.
 * @param replacement Node the handle holds afterwards.
 */
void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle, struct CacheResourceBlockView *replacement) {
    s32 counter;
    s32 count;
    struct CacheResourceBlockView *node;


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
        Heap_FreeAllocation(&g_runtimeHeap, node->data);
        Cache_ReleasePendingResourceEntry(0, node);
#line 81
    }
    ((*(void **)handle) = (replacement));

}

void Cache_ReplaceResourcePairFirst(s32 unusedCache, ResourceNodePair *resourcePair, CacheResourceNode *replacementResource) {
    ResourceNodePair *pairToUpdate;
    CacheResourceNode *newFirstResource;
    CacheResourceNode *node;

    pairToUpdate = resourcePair;
    newFirstResource = replacementResource;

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

}

void Cache_TouchResourceByKey(s32 unusedCache, s32 resourceKey) {
    HashNode *node;
    void *value;
    void **out;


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

}

/**
 * Requests a resource whose first word holds its word count. The count is read straight from the source, then the
 * whole resource is requested.
 * @param unusedCache Unused cache argument kept for the call shape.
 * @param resourceHandle Receives the resource data pointer.
 * @param resourceKey Resource key and source offset.
 * @param loadTag Spare tag passed to the request.
 * @param direct Non zero to read on the caller.
 * @return The cache node handle, or null when the request is not ready.
 */
void **Cache_RequestWordCountedResource(s32 unusedCache, void **resourceHandle, s32 resourceKey, void *loadTag, s32 direct) {
    void **resource;
    s32 size;

    Cache_ReadSource((uint32_t)resourceKey, sizeof(size), &size);
    resource = Cache_RequestResource(0, resourceKey, resourceKey, ((size * 4) + 15) & ~7,
                             0, 0, 0, loadTag, direct);
    if (resource != 0) {
        *resourceHandle = ((void *)(*(void * *)resource));
#line 294
        return resource;
    }
    return 0;
}

/**
 * Requests a pinned resource whose first word holds its word count. The count is read straight from the source, then
 * the whole resource is requested on the caller.
 * @param unusedCache Unused cache argument kept for the call shape.
 * @param handle Receives the resource data pointer.
 * @param resourceKey Resource key and source offset.
 * @param loadTag Spare tag passed to the request.
 * @return The cache node handle.
 */
void *Cache_RequestWordCountedResourcePinned(s32 unusedCache, void **handle, s32 resourceKey, void *loadTag) {
    void **resource;
    s32 size;

    Cache_ReadSource((uint32_t)resourceKey, sizeof(size), &size);
    resource = Cache_RequestResource(0, resourceKey, resourceKey, ((size * 4) + 15) & ~7, 27, 0, 0, loadTag, 1);
    if (resource == 0) {
        G_Fatal("the pinned resource at %#x of %d words did not load", (unsigned)resourceKey, (int)size);
    }
    *handle = ((void *)(*(void **)resource));
    return resource;
}

/**
 * Requests one section of a pack directory that is already in memory, on the caller. The section is located inside
 * the directory and read from the mapped pack section the directory itself came from, so the bank key must be the
 * resource address of that directory. Sections of the root world and of a level go through Cache_RequestSection.
 * @param unusedCache Unused cache argument kept for the call shape.
 * @param handle Pack directory.
 * @param sectionSelector Section number inside the pack.
 * @param resourceKey Resource address of the bank the directory belongs to.
 * @param world Owner passed to the decoder.
 * @param resourceTag Decoder of the section.
 * @param loadTag Spare tag passed to the request.
 * @return The cache node handle.
 */
void **Cache_RequestPackSection(s32 unusedCache, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag) {
    s32 sectionByteCount;
    s32 sectionSource;

    (void)unusedCache;
    sectionSource = LocatePackSection(handle, resourceKey, sectionSelector, &sectionByteCount);
    void **section = (void **)Cache_RequestResource(0, sectionSource, sectionSource, sectionByteCount, 27, (uintptr_t)world, resourceTag, loadTag, 1);
    if (section == 0) {
        G_Fatal("pack section %d at %#x of %d bytes did not load", (int)sectionSelector, (unsigned)sectionSource, (int)sectionByteCount);
    }
    return section;
}
