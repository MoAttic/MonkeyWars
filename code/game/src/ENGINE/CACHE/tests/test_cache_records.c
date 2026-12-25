/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The records of the resource cache over the real cache units: the frame stamp every use writes, the counts of the node
 * and request lists, the frame slot that keeps a drawn node, and the eviction that walks the recency list from the node
 * used longest ago. Eviction has to free memory here, for a full heap and for the drain between two levels. */
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "COMMON/MANAGER.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/RESOURCE_CACHE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "SYSTEM/LIST.H"
#include "UTIL/HEAP.H"
#include "test_check.h"

#include <stdalign.h>
#include <string.h>

/* The counters beside the shipped constants, which point at the rest of the game. */
int g_resourceCacheNodeCapacity;
s32 g_resourceHashBucketCount;
u32 g_resourceHashSlotCount;
struct Manager g_resourceRequestManager;

extern void *g_resourceAllocationCandidate;
extern void Cache_InitializeResourceCache(s32 unused, s32 count);
extern void Cache_RunCompactionPasses(s32 unused);
extern struct CacheResourceBlockView *Cache_AllocateResource(s32 unused, s32 bytes, u32 flags, void *context);
extern struct CacheResourceBlockView *Cache_AllocResourceBlock(s32 unused, void *request, s32 bytes);
extern void Cache_LockResource(void *unused, CacheResourceNode *resource);
extern void Cache_UnlockResource(void *unused, CacheResourceNode *resource);
extern void Cache_TouchResource(void *unused, void *resource);
extern void Cache_TouchResourceByKey(s32 unused, s32 key);
extern void *Cache_RetainResourceByKey(s32 unused, s32 key);
extern void *Cache_AcquireLoadRequest(void);
extern void Cache_RecycleLoadRequest(s32 unused, void *request);
extern ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference);
extern int Cache_GetFreeResourceNodeCount(void);
extern void Cache_SelectResourceSlot(s32 unused, s32 slot);
extern s32 Cache_FinishResourceSlot(void);
extern void Cache_MarkResourceInUse(s32 unused, CacheResourceNode *resource);
extern void Cache_ClearCurrentResourceSlot(void);
extern void Cache_WaitForResourceSlotRelease(void);

enum {
    HEAP_BYTES = 1U << 20U,
    BLOCK_BYTES = 64,
    LARGE_BYTES = 1U << 16U,
    STALE_FRAMES = 5,
    KEEP_RECENT = 1,
    TAKE_RECENT = 0
};

static const unsigned NODE_RETAINED = 0x100U;
static const unsigned NODE_SLOT_0 = 0x200U;
static const unsigned NODE_SLOT_1 = 0x400U;

static alignas(16) char s_heap[HEAP_BYTES];

/**
 * Seam: the memory size of the run.
 * @return The size of a machine with the larger node pool.
 */
u32 Defs_GetMemorySize(void) {
    return 0x800000;
}

/**
 * Seam: the block move of the heap compaction.
 * @param destination New place of the block.
 * @param source Old place of the block.
 * @param bytes Size of the block.
 */
void Defs_MoveMemory(u8 *destination, u8 *source, s32 bytes) {
    memmove(destination, source, (size_t)bytes);
}

/**
 * Seam: the clip cache, which holds nothing here.
 * @param node Node that leaves the cache.
 */
void Anim_ClipDropNode(const void *node) {
    (void)node;
}

/**
 * Seam: the fatal stop, which fails the test.
 * @param format Text of the stop.
 */
_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}

/**
 * Loads a block that nothing holds, so it may be evicted.
 * @param bytes Size of the block.
 * @return The node of the block.
 */
static CMemEntry *load_free(s32 bytes) {
    struct CacheResourceBlockView *block = Cache_AllocateResource(0, bytes, 0, NULL);
    Test_Check(block != NULL, "a block is loaded");
    Cache_UnlockResource(NULL, (CacheResourceNode *)block);
    return (CMemEntry *)block;
}

/**
 * Runs the cache step of a number of frames.
 * @param frames Number of frames.
 */
static void run_frames(int frames) {
    for (int i = 0; i < frames; i++) {
        Cache_RunCompactionPasses(0);
    }
}

/**
 * Measures the largest block the heap could still give out.
 * @return The size in bytes.
 */
static u32 largest_free_block(void) {
    s32 total;
    u32 largest;
    Heap_GetFreeByteCounts(&g_runtimeHeap, &total, &largest);
    return largest;
}

/** Startup writes the live records, whatever they held before. */
static void test_startup(void) {
    g_resourceActivityState.active = 9;
    g_resourceActivityState.count = 77;
    g_resourceSlotActivity[0] = g_resourceSlotActivity[1] = 3;
    g_resourceSlotOwners[0] = g_resourceSlotOwners[1] = 1;
    g_resourceAllocationCandidate = s_heap;

    Heap_InitializeArena(&g_runtimeHeap, s_heap, HEAP_BYTES);
    Cache_InitializeResourceCache(0, 0);

    Test_Check(g_resourceActivityState.active == 1 && g_resourceActivityState.count == 0, "the frame stamp starts at 0");
    Test_Check(g_resourceCacheManager.selectedSlot == -1, "no slot is selected before the first frame");
    Test_Check(g_resourceCacheManager.slotProtected[0] == 1 && g_resourceCacheManager.slotProtected[1] == 1,
               "both slots start protected");
    Test_Check(g_resourceSlotActivity[0] == 0 && g_resourceSlotActivity[1] == 0, "no slot holds a node");
    Test_Check(g_resourceSlotOwners[0] == 0 && g_resourceSlotOwners[1] == 0, "no slot waits for a release");
    Test_Check(g_resourceAllocationCandidate == NULL, "compaction starts at the first block");
}

/** The counters read the counts of the lists themselves. */
static void test_counts(void) {
    Test_Check(Cache_GetResourceEntryCount() == 0 && Cache_ReadResourceEntryCount() == 0 &&
               Cache_QueryResourceEntryCount() == 0, "a new cache holds no node");
    Test_Check(Cache_GetAvailableRequestCount() == g_resourceCacheNodeCapacity, "every request is available");

    CMemEntry *node = load_free(BLOCK_BYTES);
    Test_Check(Cache_GetResourceEntryCount() == 1 && Cache_ReadResourceEntryCount() == 1 &&
               Cache_QueryResourceEntryCount() == 1, "a loaded node is counted");
    Test_Check(Cache_GetFreeResourceNodeCount() == g_resourceCacheNodeCapacity - 1, "a loaded node is not free");
    Test_Check(Cache_AcquireLoadRequest() != NULL, "a request is taken");
    Test_Check(Cache_GetAvailableRequestCount() == g_resourceCacheNodeCapacity - 1, "a taken request is not available");
    Cache_RecycleLoadRequest(0, g_resourcePendingRequests.head);
    Test_Check(Cache_GetAvailableRequestCount() == g_resourceCacheNodeCapacity, "a recycled request is available");

    Test_Check(Cache_EvictResource(0, 2, TAKE_RECENT) > 0 && node->flags == 0, "the node is evicted");
    Test_Check(Cache_GetResourceEntryCount() == 0, "an evicted node is not counted");
}

/** The node used longest ago goes first, a recent node only on request and a held node never. */
static void test_eviction(void) {
    CMemEntry *first = load_free(BLOCK_BYTES);
    CMemEntry *second = load_free(BLOCK_BYTES);
    CMemEntry *third = load_free(BLOCK_BYTES);
    const s32 start = g_resourceActivityState.count;

    Test_Check(Cache_EvictResource(0, 2, KEEP_RECENT) == 0 && Cache_GetResourceEntryCount() == 3, "recent nodes are kept");
    Test_Check(Cache_EvictResource(0, 2, TAKE_RECENT) > 0, "a recent node is freed on request");
    Test_Check(first->flags == 0 && second->flags != 0 && third->flags != 0, "the oldest node goes first");
    Test_Check(g_resourceRecencyList.tail == second && Cache_GetResourceEntryCount() == 2, "the list ends at the next node");

    run_frames(3);
    Test_Check(g_resourceActivityState.count == start + 3, "each frame advances the stamp");
    Cache_TouchResource(NULL, second);
    Test_Check(second->lastUsed == start + 3 && g_resourceRecencyList.head == second, "a use writes the frame stamp");
    run_frames(STALE_FRAMES - 4);
    Test_Check(Cache_EvictResource(0, 2, KEEP_RECENT) == 0, "a node four frames old is recent");
    run_frames(1);
    Test_Check(Cache_EvictResource(0, 2, KEEP_RECENT) > 0 && third->flags == 0, "a node five frames old is freed");
    Test_Check(Cache_EvictResource(0, 2, KEEP_RECENT) == 0 && second->flags != 0, "the touched node stays");

    CMemEntry *fresh = load_free(BLOCK_BYTES);
    Test_Check(fresh->lastUsed == start + STALE_FRAMES, "a new node carries the frame stamp");
    Test_Check(Cache_EvictResource(0, 2, KEEP_RECENT) == 0, "a new node is recent");

    /* the oldest node is held, so the walk goes on to the next one */
    Cache_LockResource(NULL, (CacheResourceNode *)second);
    Cache_TouchResource(NULL, fresh);
    run_frames(STALE_FRAMES);
    Test_Check(g_resourceRecencyList.tail == second, "the held node is the oldest");
    Test_Check(Cache_EvictResource(0, 2, KEEP_RECENT) > 0 && fresh->flags == 0, "the walk passes a held node");
    Test_Check(Cache_EvictResource(0, 2, TAKE_RECENT) == 0 && ((unsigned)second->flags & NODE_RETAINED), "a held node stays");
    Cache_UnlockResource(NULL, (CacheResourceNode *)second);
    Test_Check(Cache_EvictResource(0, 2, KEEP_RECENT) > 0 && Cache_GetResourceEntryCount() == 0, "a released node is freed");
}

/** An evicted node takes its key along and gives its request back. */
static void test_keyed_eviction(void) {
    ResourceLoadRequest *request = Cache_AcquireLoadRequest();
    Test_Check(request != NULL, "a request is taken");
    request->key = 10;
    request->priority = BLOCK_BYTES;
    request->mode = 0;
    request->node = Cache_AllocResourceBlock(0, request, BLOCK_BYTES);
    Test_Check(request->node != NULL, "the request has a node");
    List_RemoveIntrusive(&g_resourcePendingRequests, request);
    List_AppendIntrusive(&g_resourceCompletionRequests, request);
    Test_Check(Cache_FinalizeResourceLoad(0, request, 1) == request, "the load is finished");
    CMemEntry *node = request->node;

    run_frames(2);
    Cache_TouchResourceByKey(0, 10);
    Test_Check(node->lastUsed == g_resourceActivityState.count, "a use by key writes the frame stamp");
    run_frames(1);
    Test_Check(Cache_RetainResourceByKey(0, 10) == node && node->lastUsed == g_resourceActivityState.count,
               "a retained key writes the frame stamp");
    Cache_UnlockResource(NULL, (CacheResourceNode *)node);

    Test_Check(Cache_EvictResource(0, 2, TAKE_RECENT) > 0, "the node is freed");
    Test_Check(Cache_RetainResourceByKey(0, 10) == NULL, "its key is gone");
    Test_Check(Cache_GetAvailableRequestCount() == g_resourceCacheNodeCapacity, "its request is available");
}

/** A node drawn in a frame stays until the slot of that frame is released. */
static void test_slots(void) {
    CMemEntry *node = load_free(BLOCK_BYTES);
    CacheResourceNode *drawn = (CacheResourceNode *)node;

    Cache_SelectResourceSlot(0, 1);
    Test_Check(g_resourceCacheManager.selectedSlot == 1 && g_resourceCacheManager.slotProtected[1] == 1, "slot 1 is built");
    Cache_MarkResourceInUse(0, drawn);
    Cache_MarkResourceInUse(0, drawn);
    Test_Check(((unsigned)node->flags & NODE_SLOT_1) && g_resourceSlotActivity[1] == 1, "a drawn node is marked once");
    Test_Check(Cache_FinishResourceSlot() == 1 && g_resourceCacheManager.selectedSlot == -1, "a built frame is kept");
    Test_Check(Cache_EvictResource(0, 2, TAKE_RECENT) == 0, "a drawn node stays");
    Cache_WaitForResourceSlotRelease();
    Test_Check(!((unsigned)node->flags & NODE_SLOT_1) && g_resourceSlotActivity[1] == 0 && g_resourceSlotOwners[1] == 0,
               "the finished slot is released");
    Test_Check(g_resourceCacheManager.slotProtected[1] == 1, "a finished slot stays protected");

    /* a drain in the middle of a frame drops the frame */
    Cache_SelectResourceSlot(0, 0);
    Cache_MarkResourceInUse(0, drawn);
    Test_Check(((unsigned)node->flags & NODE_SLOT_0) && g_resourceSlotActivity[0] == 1, "slot 0 marks its own flag");
    Cache_WaitForResourceSlotRelease();
    Test_Check(!((unsigned)node->flags & NODE_SLOT_0) && g_resourceSlotActivity[0] == 0, "the open slot is released");
    Cache_MarkResourceInUse(0, drawn);
    Test_Check(!((unsigned)node->flags & NODE_SLOT_0), "a dropped frame marks nothing");
    Test_Check(Cache_FinishResourceSlot() == 0, "a dropped frame is not shown");

    Cache_SelectResourceSlot(0, 0);
    Cache_MarkResourceInUse(0, drawn);
    Cache_ClearCurrentResourceSlot();
    Test_Check(!((unsigned)node->flags & NODE_SLOT_0) && Cache_FinishResourceSlot() == 0, "a cleared slot drops the frame");
    Test_Check(Cache_EvictResource(0, 2, TAKE_RECENT) > 0, "the released node is freed");
}

/** A full heap makes room from stale nodes, and the drain between two levels empties the cache. */
static void test_full_heap(void) {
    const u32 empty = largest_free_block();
    CMemEntry *oldest = load_free(LARGE_BYTES);
    CMemEntry *held = (CMemEntry *)Cache_AllocateResource(0, LARGE_BYTES, 0, NULL);
    Test_Check(held != NULL, "a held block is loaded");
    while (largest_free_block() >= LARGE_BYTES + sizeof(HeapArenaBlock)) {
        load_free(LARGE_BYTES);
    }
    const int entries = Cache_GetResourceEntryCount();
    Test_Check(entries > 2, "the heap is full of blocks");

    Test_Check(Cache_AllocateResource(0, LARGE_BYTES, 0, NULL) == NULL && Cache_GetResourceEntryCount() == entries,
               "recent blocks are not thrown out");
    run_frames(STALE_FRAMES);
    const void *place = oldest->resource;
    Test_Check(load_free(LARGE_BYTES)->resource == place && oldest->flags == 0, "a new block takes the oldest one's place");
    Test_Check(Cache_GetResourceEntryCount() == entries, "one block makes room for one block");

    Cache_DrainAndCompactResources(0);
    Test_Check(Cache_GetResourceEntryCount() == 1 && ((unsigned)held->flags & NODE_RETAINED), "a drain keeps the held block only");
    Cache_UnlockResource(NULL, (CacheResourceNode *)held);
    Cache_DrainAndCompactResources(0);
    Test_Check(Cache_GetResourceEntryCount() == 0 && g_resourcesByAddress.count == 0, "a drain empties the cache");
    Test_Check(Cache_GetFreeResourceNodeCount() == g_resourceCacheNodeCapacity, "every node is free");
    Test_Check(largest_free_block() == empty, "a drain gives all memory back");
}

/**
 * Runs every check in one cache, in order.
 * @return 0 when all checks pass.
 */
int main(void) {
    test_startup();
    test_counts();
    test_eviction();
    test_keyed_eviction();
    test_slots();
    test_full_heap();
    return 0;
}
