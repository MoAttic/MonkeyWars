#include <stddef.h>
#include "COMMON/MANAGER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "SYSTEM/LIST.H"
#include "COMMON/GLOBALS.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "ENGINE/CACHE/CACHE/CACHE_ALLOCRESOURCEBLOCK.H"

extern struct CacheResourceBlockView *Cache_AcquireResourceNodeWithEviction(s32, u32);

extern void Cache_InsertResourceByAddress(s32 unused, void *object);

extern void Cache_ReleasePendingResourceEntry(s32 unused0, void *entryAddress);

/* Takes a node from the pool and gives it a heap block of byteCount bytes, from the back of the heap when fromBack is
 * set. nodeFlags are the flags the node keeps once it holds its block. Returns null, with the node back in the pool,
 * when no node or no block is to be had. */
static struct CacheResourceBlockView *allocate_node(s32 byteCount, s32 fromBack, u32 evictionFlags, u32 nodeFlags) {
    struct CacheResourceBlockView *node = Cache_AcquireResourceNodeWithEviction(0, evictionFlags);

    if (node == NULL) {
        return NULL;
    }
    node->third++;
    node->fourth = (s32)((u32)node->fourth | 0x100U);
    node->data = Cache_AllocateHeapWithEviction(0, (u32)byteCount, fromBack, evictionFlags);
    if (node->data != NULL) {
        node->second = byteCount;
        node->fourth = (s32)((u32)node->fourth | nodeFlags);
        Cache_InsertResourceByAddress(0, node);
        return node;
    }
    node->third--;
    if (node->third == 0) {
        node->fourth = (s32)((u32)node->fourth & ~0x100U);
    }
    Cache_ReleasePendingResourceEntry(0, node);
    return NULL;
}

struct CacheResourceBlockView *Cache_AllocResourceBlock(s32 unusedCache, void *handle, s32 total) {
    (void)unusedCache;
    const u32 flags = (u32)((ResourceLoadRequest *)handle)->mode;

    return allocate_node(total, (s32)((flags >> 5U) & 1U), flags, flags);
}

struct CacheResourceBlockView *Cache_AllocatePinnedResourceBlock(s32 unused0, s32 byteCount) {
    (void)unused0;
    return allocate_node(byteCount, 1, 34U, 0x22U);
}

/** Replace the global object word. */
void Cache_SetResourceActivityState(unsigned int value) {
    g_resourceActivityState.active = (s32)value;
}

int Cache_GetResourceActivityState(void) {
    return g_resourceActivityState.active;
}

/** Returns how many load requests are available. */
int Cache_GetAvailableRequestCount(void) {
    return g_resourceAvailableRequests.count;
}

int Cache_GetFreeResourceNodeCount(void) {
    return g_resourceFreeNodeCount;
}

/** Returns how many nodes the cache holds. */
int Cache_GetResourceEntryCount(void) {
    return g_resourceRecencyList.count;
}

/** Returns how many nodes the cache holds. */
int Cache_ReadResourceEntryCount(void) {
    return g_resourceRecencyList.count;
}

/** Returns how many nodes the cache holds. */
int Cache_QueryResourceEntryCount(void) {
    return g_resourceRecencyList.count;
}

extern void Cache_ReleaseResourceCompletely(void *, void *);

/* Frees a block from Cache_AllocateMemory: releases the heap node stored 16 bytes before it under the heap lock. A null
 * pointer, what a failed allocation returns, is nothing to free. */
void Cache_FreeMemory(void *allocation) {
    void *resource;

    if (allocation == NULL) {
        return;
    }
    resource = *(void **)(void *)((unsigned char *)allocation - 16);
    Cache_ReleaseResourceCompletely(0, resource);
}

struct CacheResourceBlockView *Cache_AllocateResourceNodeStorage(s32 arg0_unused, s32 byteCount, u32 allocationFlags) {
    (void)arg0_unused;
    return allocate_node(byteCount, (s32)((allocationFlags >> 5U) & 1U), allocationFlags, allocationFlags);
}
