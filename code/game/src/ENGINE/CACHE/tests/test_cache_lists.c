/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The request lists of the resource cache over the real cache units. A load request goes from the available list to the
 * pending list, waits on the completion list while it loads, and Cache_FinalizeResourceLoad puts it back on the pending
 * list or frees it. Every step checks the links of all five lists, and a sanitizer build stops on a list address that is
 * not the list itself. */
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "COMMON/MANAGER.H"
#include "PORT/LOAD_SOURCE.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "SYSTEM/LIST.H"
#include "UTIL/HEAP.H"
#include "test_check.h"

#include <stdalign.h>

/* The counters beside the shipped constants, which point at the rest of the game. */
int g_resourceCacheNodeCapacity;
s32 g_resourceHashBucketCount;
u32 g_resourceHashSlotCount;
struct Manager g_resourceRequestManager;

extern s32 g_resourceFreeNodeCount;
extern void Cache_InitializeResourceCache(s32 unused, s32 count);
extern void *Cache_AcquireLoadRequest(void);
extern struct CacheResourceBlockView *Cache_AllocResourceBlock(s32 unused, void *request, s32 bytes);
extern ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference);
extern void Cache_DetachResourceRequest(void *unused, void *node);
extern void *Cache_RetainResourceByKey(s32 unused, s32 key);
extern CachedResource *Cache_RequestPairedResource(s32 unused, s32 key, CachedResource *first, CachedResource *second,
                                                   s32 mode, void *owner, void *tag, void *spare, s32 async);

enum { HEAP_BYTES = 1U << 20U, BLOCK_BYTES = 64 };

static const unsigned NODE_RETAINED = 0x100U;

static alignas(16) char s_heap[HEAP_BYTES];
static int s_decodes;

/* The seams outside the cache: the memory size, the clip cache and the fatal stop. */
u32 Defs_GetMemorySize(void) {
    return 0x800000;
}

void Anim_ClipDropNode(const void *node) {
    (void)node;
}

_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}

/** Follows one list in both directions and checks its ends and its count. */
static void check_links(const IntrusiveList *list, const char *name) {
    s32 count = 0;
    char *last = NULL;
    for (char *node = list->head; node != NULL && count <= list->count; node = *(char **)(node + list->nextOffset)) {
        Test_Check(*(char **)(node + list->prevOffset) == last, name);
        last = node;
        count++;
    }
    Test_Check(count == list->count && last == list->tail, name);
}

/** Checks the size of the three request lists, the links of all five lists and that no request or node is lost. */
static void check_lists(s32 pending, s32 completion, const char *step) {
    Test_Check(g_resourcePendingRequests.count == pending, step);
    Test_Check(g_resourceCompletionRequests.count == completion, step);
    Test_Check(g_resourceAvailableRequests.count == g_resourceCacheNodeCapacity - pending - completion, step);
    Test_Check(g_resourceRecencyList.count == g_resourceCacheNodeCapacity - g_resourceFreeNodeCount, step);
    check_links(&g_resourceAvailableRequests, "the available list is linked");
    check_links(&g_resourcePendingRequests, "the pending list is linked");
    check_links(&g_resourceCompletionRequests, "the completion list is linked");
    check_links(&g_resourceRecencyList, "the recency list is linked");
    check_links(&g_resourcesByAddress, "the address list is linked");
}

/** Takes a request and puts it on the completion list, as Cache_RequestResource does before a read. */
static ResourceLoadRequest *start_load(s32 key, s32 priority, bool withNode) {
    ResourceLoadRequest *request = Cache_AcquireLoadRequest();
    Test_Check(request != NULL && g_resourcePendingRequests.head == request, "a taken request is pending");
    request->key = key;
    request->priority = priority;
    request->mode = 0;
    request->node = withNode ? Cache_AllocResourceBlock(0, request, BLOCK_BYTES) : NULL;
    Test_Check(!withNode || request->node != NULL, "the request has a node");
    List_RemoveIntrusive(&g_resourcePendingRequests, request);
    List_AppendIntrusive(&g_resourceCompletionRequests, request);
    return request;
}

static void count_decode(uintptr_t argument, ResourceLoadRequest *request) {
    Test_Check(argument == 7 && request->key == 40, "the decoder gets its request");
    s_decodes++;
}

int main(void) {
    Heap_InitializeArena(&g_runtimeHeap, s_heap, HEAP_BYTES);
    Cache_InitializeResourceCache(0, 0);
    check_lists(0, 0, "a new cache has every request available");

    ResourceLoadRequest *first = start_load(10, 100, true);
    ResourceLoadRequest *second = start_load(20, 100, true);
    CachedResource *firstNode = first->node;
    CachedResource *secondNode = second->node;
    check_lists(0, 2, "two loads wait for completion");

    Test_Check(Cache_FinalizeResourceLoad(0, first, 1) == first, "a new key keeps its request");
    check_lists(1, 1, "a finished load leaves the completion list for the pending list");
    Test_Check(g_resourcePendingRequests.head == first && g_resourceCompletionRequests.head == second,
               "each load is on its own list");
    Test_Check(firstNode->owner == first && firstNode->count == 0 && !((unsigned)firstNode->flags & NODE_RETAINED),
               "the node belongs to the request and its load reference is dropped");
    Test_Check(Cache_FinalizeResourceLoad(0, second, 0) == second, "the second key keeps its request");
    check_lists(2, 0, "both loads are pending");
    Test_Check(g_resourcePendingRequests.head == second && g_resourcePendingRequests.tail == first,
               "the last finished load is first");
    Test_Check(secondNode->count == 1 && ((unsigned)secondNode->flags & NODE_RETAINED), "a kept reference retains the node");

    Test_Check(Cache_FinalizeResourceLoad(0, start_load(30, 100, false), 1) == NULL, "a load without a node ends");
    check_lists(2, 0, "a load without a node is available again");

    const s32 freeNodes = g_resourceFreeNodeCount;
    Test_Check(Cache_FinalizeResourceLoad(0, start_load(10, 100, true), 1) == first, "an equal load gives way");
    check_lists(2, 0, "the equal load is available again");
    Test_Check(g_resourceFreeNodeCount == freeNodes, "the node of the equal load is free");

    ResourceLoadRequest *larger = start_load(10, 200, true);
    Test_Check(Cache_FinalizeResourceLoad(0, larger, 0) == larger, "a larger load replaces the first");
    check_lists(2, 0, "the replaced load is available again");
    Test_Check(g_resourceFreeNodeCount == freeNodes && g_resourceAvailableRequests.head == first,
               "the replaced request and its node are free");
    Test_Check(Cache_RetainResourceByKey(0, 10) == larger->node, "the key names the larger load");
    check_lists(2, 0, "a retained node keeps the lists");

    Cache_DetachResourceRequest(NULL, larger->node);
    check_lists(1, 0, "a detached request is available again");
    Test_Check(Cache_RetainResourceByKey(0, 10) == NULL, "a detached key is gone");

    /* the queued path: the completion runs the decoder and finalizes the request */
    Test_Check(Cache_RequestPairedResource(0, 40, secondNode, NULL, 0, (void *)7, (void *)count_decode, NULL, 0) == NULL,
               "a queued pair is not ready");
    check_lists(1, 1, "a queued pair waits for completion");
    Cache_PumpLoads();
    check_lists(2, 0, "a decoded pair is pending");
    Test_Check(s_decodes == 1 && secondNode->count == 1, "the pair is decoded once and its load reference is dropped");
    Test_Check(Cache_RequestPairedResource(0, 40, secondNode, NULL, 0, (void *)7, (void *)count_decode, NULL, 0) == secondNode,
               "the pair is ready");
    return 0;
}
