#include "COMMON/MANAGER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "TYPES.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "SYSTEM/LIST.H"

/* 802508E0_12.CPP */

extern struct CacheResourceBlockView *Cache_AcquireResourceNodeWithEviction(s32, u32);

extern void Cache_InsertResourceByAddress(s32 unused, void *object);

extern void Cache_ReleasePendingResourceEntry(s32 unused0, void *entryAddress);

/** Read the global word at VRAM 0x8010517C. */

/** Read the global word at VRAM 0x8010513C. */

struct CacheResourceBlockView *Cache_AllocResourceBlock(s32 unusedCache, void *handle, s32 total) {
    struct CacheResourceBlockView *node;
    void *result;
    u32 flags;

    flags = ((ResourceLoadRequest *)handle)->mode;
    node = Cache_AcquireResourceNodeWithEviction(0, flags);
    if (node != 0) {
        node->third++;
        node->fourth |= 0x100;
        result = Cache_AllocateHeapWithEviction(0, total, (flags >> 5) & 1, flags);
        node->data = result;
        if (result != 0) {
            node->second = total;
            node->fourth |= flags;
            Cache_InsertResourceByAddress(0, node);
        } else {
            node->third--;
            if (node->third == 0) {
                node->fourth &= ~0x100;
            }
            Cache_ReleasePendingResourceEntry(0, node);
#line 59
            node = 0;
        }
    }
    return node;
}

struct CacheResourceBlockView *Cache_AllocatePinnedResourceBlock(s32 unused0, s32 byteCount) {
    struct CacheResourceBlockView *node;
    void *result;

    node = Cache_AcquireResourceNodeWithEviction(0, 34U);
    if (node != 0) {
        node->third++;
        node->fourth |= 0x100;
        result = Cache_AllocateHeapWithEviction(0, byteCount, 1, 34U);
        node->data = result;
        if (result != 0) {
            node->second = byteCount;
            node->fourth |= 0x22;
            Cache_InsertResourceByAddress(0, node);
        } else {
            node->third--;
            if (node->third == 0) {
                node->fourth &= ~0x100;
            }
            Cache_ReleasePendingResourceEntry(0, node);
#line 107
            node = 0;
        }
    }
    return node;
}

/** Replace the global object word. */
void Cache_SetResourceActivityState(unsigned int value) {
    g_resourceActivityState.active = value;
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

int Cache_ReturnZero(void) {
    return 0;
}

/* 802508E0_13.CPP */
extern void Cache_ReleaseResourceCompletely(void *, void *);

/* Frees a block from Cache_AllocateMemory: releases the heap node stored 16 bytes before it under the heap lock. */
void Cache_FreeMemory(void *allocation) {
    void *resource;

    resource = *(void **)((unsigned char *)allocation - 16);
    Cache_ReleaseResourceCompletely(0, resource);
}

struct CacheResourceBlockView *Cache_AllocateResourceNodeStorage(s32 arg0_unused, s32 byteCount, u32 allocationFlags) {
    struct CacheResourceBlockView *node;
    void *result;

    node = Cache_AcquireResourceNodeWithEviction(0, allocationFlags);
    if (node != 0) {
        node->third++;
        node->fourth |= 0x100;
        result = Cache_AllocateHeapWithEviction(0, byteCount, (allocationFlags >> 5) & 1, allocationFlags);
        node->data = result;
        if (result != 0) {
            node->second = byteCount;
            node->fourth |= allocationFlags;
            Cache_InsertResourceByAddress(0, node);
            return node;
        }
        node->third--;
        if (node->third == 0) {
            node->fourth &= ~0x100;
        }
        Cache_ReleasePendingResourceEntry(0, node);
#line 217
        node = 0;
    }
    return node;
}
