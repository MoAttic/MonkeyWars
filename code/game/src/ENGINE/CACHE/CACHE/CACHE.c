#include "SYSTEM/LIST.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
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
#include <stdint.h>
#include "ENGINE/CACHE/CACHE/CACHE.H"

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




extern void * g_resourceHashBuckets;


/**
 * Replaces the node a handle holds and frees the old node once nothing references it.
 * @param unused Unused cache argument kept for the call shape.
 * @param handle Handle that holds the node.
 * @param replacement Node the handle holds afterwards.
 */
void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle, struct CacheResourceBlockView *replacement) {
    (void)unused;
    struct CacheResourceBlockView *node;

    node = *handle;
    node->fourth = (s32)((u32)node->fourth & ~2U);
    if (node->third != 0) {
        node->third = 0;
        node->fourth = (s32)((u32)node->fourth & ~0x100U);
    }
    if (!((u32)node->fourth & 0x702U)) {
        Cache_DetachResourceRequest(0, node);
        Heap_FreeAllocation(&g_runtimeHeap, node->data);
        Cache_ReleasePendingResourceEntry(0, node);
#line 81
    }
    *handle = replacement;

}

/* Drops one reference of a node, if there is one. A node with no reference left loses its pin. */
static void release_reference(CacheResourceNode *node) {
    if (node == 0) {
        return;
    }
    node->references -= 1;
    if (node->references == 0) {
        node->flags &= ~0x100U;
    }
}

void Cache_ReplaceResourcePairFirst(s32 unusedCache, ResourceNodePair *resourcePair, CacheResourceNode *replacementResource) {
    (void)unusedCache;
    release_reference((CacheResourceNode *)(resourcePair->first));
    release_reference((CacheResourceNode *)(resourcePair->second));
    resourcePair->first = replacementResource;
}

void *Cache_FindHashValue(s32 resourceKey);

/* Gives the value the hash table holds for a resource key, or null. */
void *Cache_FindHashValue(s32 resourceKey) {
    const u32 key = (u32)resourceKey;
    const u32 hash = (key << 5U) ^ (key >> 1U) ^ (key >> 9U) ^ (key >> 17U);
    HashNode *node = (HashNode *)g_resourceHashBuckets + (hash & g_resourceHashEvenIndexMask);

    while (node != 0) {
        if (node->key == resourceKey) {
            return (void *)(node->value);
        }
        node = (HashNode *)(node->next);
    }
    return 0;
}

void Cache_TouchResourceByKey(s32 unusedCache, s32 resourceKey) {
    (void)unusedCache;
    void *value = Cache_FindHashValue(resourceKey);

    if (value != 0) {
        void *object = *(void **)value;
        ((CachedResource *)object)->stamp = g_resourceActivityState.count;
        List_MoveIntrusiveToHead(&g_resourceRecencyList, object);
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
/* Reads the word count a resource starts with and returns the bytes to request for it, or 0 for a count no resource can
 * have: a negative one or one whose byte size does not fit in 32 bits. */
static u32 word_counted_size(s32 resourceKey, s32 *words) {
    Cache_ReadSource((uint32_t)resourceKey, sizeof(*words), words);
    if (*words < 0 || *words > (INT32_MAX - 15) / 4) {
        return 0;
    }
    return ((u32)*words * 4U + 15U) & ~7U;
}

void **Cache_RequestWordCountedResource(s32 unusedCache, void **resourceHandle, s32 resourceKey, const void *loadTag, s32 direct) {
    (void)unusedCache;
    void **resource;
    s32 words;
    const u32 size = word_counted_size(resourceKey, &words);

    if (size == 0U) {
        return 0;
    }
    resource = (void **)Cache_RequestResource(0, (u32)resourceKey, (u32)resourceKey, size, 0, 0, 0, loadTag, (u32)direct);
    if (resource != 0) {
        *resourceHandle = *resource;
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
void *Cache_RequestWordCountedResourcePinned(s32 unusedCache, void **handle, s32 resourceKey, const void *loadTag) {
    (void)unusedCache;
    void **resource;
    s32 words;
    const u32 size = word_counted_size(resourceKey, &words);

    resource = size != 0U ? (void **)Cache_RequestResource(0, (u32)resourceKey, (u32)resourceKey, size, 27, 0, 0, loadTag, 1) : 0;
    if (resource == 0) {
        G_Fatal("the pinned resource at %#x of %d words did not load", (unsigned)resourceKey, (int)words);
    }
    *handle = *resource;
    return (void *)resource;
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
void **Cache_RequestPackSection(s32 unusedCache, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, const void *loadTag) {
    s32 sectionByteCount;
    s32 sectionSource;

    (void)unusedCache;
    sectionSource = LocatePackSection(handle, resourceKey, sectionSelector, &sectionByteCount);
    void **section = (void **)Cache_RequestResource(0, (u32)sectionSource, (u32)sectionSource, (u32)sectionByteCount, 27, (uintptr_t)world, resourceTag, loadTag, 1);
    if (section == 0) {
        G_Fatal("pack section %d at %#x of %d bytes did not load", (int)sectionSelector, (unsigned)sectionSource, (int)sectionByteCount);
    }
    return section;
}
