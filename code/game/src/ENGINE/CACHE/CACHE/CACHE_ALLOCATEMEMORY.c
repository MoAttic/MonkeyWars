#include <stdint.h>
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MANAGER.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "TYPES.H"
#include "SCENE/CACHE_INITIALIZERESOURCECACHE.H"
#include "SCENE/CACHE_ALLOCATEMEMORY.H"
#include "TYPES.H"
#include "COMMON/SELECTIONSCREENSTATE.H"


extern struct CacheResourceBlockView *Cache_AllocateResourceNodeStorage(s32, s32, u32);
extern void Cache_WaitForResourceSlotRelease(void);
extern s32 Cache_SelectAllocationCandidate(s32, s32, s32);

/* Allocates size bytes (plus a 16-byte heap header) from the scene heap under the heap lock; when the
   heap is full it purges unused resources and retries. The game uses it as its malloc. */
void *Cache_AllocateMemory(s32 size) {
    struct CacheResourceBlockView *node;
    struct CacheResourceBlockView *current;
    s32 allocation_size;
    unsigned char *payload;
    void *result;

    if (size < 0 || size > INT32_MAX - 16) {
        return 0;
    }
    allocation_size = size + 16;
    node = Cache_AllocateResourceNodeStorage(0, allocation_size, 51U);
    current = node;
    if (current == 0) {
        Cache_WaitForResourceSlotRelease();
        do {
        } while (Cache_SelectAllocationCandidate(0, 0, 0) != 0);
        Cache_CompactResourceHeap(0, 1);
        node = Cache_AllocateResourceNodeStorage(0, allocation_size, 51U);
        current = node;
    }
    if (current != 0) {
        payload = current->data;
        result = ((void *)((payload + 16)));
        ((*((void **)(void *)(payload))) = (current));
#line 108
        return result;
    }
    return 0;
}

int Cache_IsResourceRetained(void *resource) {
    return (int)((u32)((CacheResourceNode *)resource)->flags & 0x100U);
}

void Cache_RetainResource(CacheResourceNode *resource) {
    resource->references = resource->references + 1;
    resource->flags |= 0x100U;
}

void Cache_ReleaseResourceReference(CacheResourceNode *resource) {
    s32 remainingReferences;
    remainingReferences = resource->references - 1;
    resource->references = remainingReferences;
    if (remainingReferences == 0) {
        resource->flags &= ~0x100U;
    }
}
