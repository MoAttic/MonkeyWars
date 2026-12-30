/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The heap, the address hash table, the intrusive list and the resource cache give one layout for
 * one call sequence. Only offsets into the arena are digested, never addresses. */
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "COMMON/MANAGER.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/RESOURCE_CACHE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "ENGINE/CACHE_HASHTABLE.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "SYSTEM/LIST.H"
#include "UTIL/HEAP.H"
#include "qcommon/com_rng.h"

#include "determinism.h"

#include <stdalign.h>

extern void HashTable_InitializeResourceTable(s32 capacity);
extern void HashTable_SetResourceByKey(u32 key, struct ResourceLoadRequest *value);
extern void Cache_InitializeResourceCache(s32 unused, s32 count);
extern void Cache_RunCompactionPasses(s32 unused);
extern struct CacheResourceBlockView *Cache_AllocateResource(s32 unused, s32 bytes, u32 flags,
                                                             const void *context);
extern void Cache_UnlockResource(void *unused, CacheResourceNode *resource);
extern void Cache_TouchResource(void *unused, void *resource);

enum { ARENA_BYTES = 4 * 1024 * 1024, BLOCKS = 48 };

static alignas(16) char s_arena[ARENA_BYTES];

static void digest_offset(Digest *digest, const void *at) {
    digest_int(digest, at == NULL ? -1 : (int64_t)((const char *)at - s_arena));
}

static void start_heap(Digest *digest) {
    memset(s_arena, digest->poison, sizeof s_arena);
    Heap_InitializeArena(&g_runtimeHeap, s_arena, ARENA_BYTES);
}

static void digest_heap(Digest *digest) {
    for (const HeapArenaBlock *block = g_runtimeHeap.first; block != NULL;
         block = block->next_phys) {
        digest_offset(digest, block);
        digest_int(digest, block->offset);
        digest_int(digest, block->size);
    }
    for (const HeapArenaBlock *block = g_runtimeHeap.free; block != NULL; block = block->next) {
        digest_offset(digest, block);
    }
    s32 total = 0;
    u32 largest = 0;
    Heap_GetFreeByteCounts((void *)&g_runtimeHeap, &total, &largest);
    digest_int(digest, total);
    digest_int(digest, largest);
}

static s32 request_bytes(Digest *digest) {
    const uint32_t pick = next_input(digest) % 24u;
    if (pick < (uint32_t)COUNT_OF(k_sizes)) {
        return k_sizes[pick].width * k_sizes[pick].height;
    }
    return (s32)(1u + next_input(digest) % 9841u);
}

/* Front, back and fixed address allocations with frees between them, over sizes that fit and one
 * that never does. */
static void heap_scenario(Digest *digest) {
    void *held[BLOCKS] = {0};
    start_heap(digest);
    for (int step = 0; step < 600; step++) {
        const int slot = (int)(next_input(digest) % BLOCKS);
        if (held[slot] != NULL) {
            digest_int(digest, Heap_FreeAllocation((void *)&g_runtimeHeap, held[slot]));
            held[slot] = NULL;
        } else {
            const s32 bytes = request_bytes(digest);
            const uint32_t how = next_input(digest) % 3u;
            if (how == 0u) {
                held[slot] = Heap_AllocateFromFront((void *)&g_runtimeHeap, bytes);
            } else if (how == 1u) {
                held[slot] = Heap_AllocateFromBack((void *)&g_runtimeHeap, bytes);
            } else {
                const size_t slot16 = next_input(digest) % ((uint32_t)ARENA_BYTES / 16u);
                char *wanted = s_arena + slot16 * 16u;
                held[slot] = Heap_AllocateAtAddress((void *)&g_runtimeHeap, wanted, bytes);
            }
            digest_offset(digest, held[slot]);
        }
        digest_heap(digest);
    }
    Heap_CoalesceEmptyPhysicalBlocks((void *)&g_runtimeHeap);
    digest_heap(digest);
}

/* Insert, replace and remove, with capacities of one slot up to a few thousand and never more keys
 * than the capacity. */
static void hash_scenario(Digest *digest) {
    static const s32 capacities[] = {1, 37, 60, 984, 1337, 4096};
    static char values[4096];
    static u32 keys[4096];
    for (int c = 0; c < COUNT_OF(capacities); c++) {
        const s32 capacity = capacities[c];
        start_heap(digest);
        HashTable_InitializeResourceTable(capacity);
        digest_int(digest, g_resourceHashBucketCount);
        digest_int(digest, g_resourceHashSlotCount);
        int count = 0;
        for (int step = 0; step < capacity * 3 && step < 3000; step++) {
            const uint32_t pick = next_input(digest) % 4u;
            if (count < capacity && (count == 0 || pick < 2u)) {
                /* The step in the high bits keeps every new key distinct and positive. */
                keys[count] = ((u32)(step + 1) << 16u) | (next_input(digest) & 0xFFFFu);
                HashTable_SetResourceByKey(keys[count],
                                           (struct ResourceLoadRequest *)&values[count]);
                count++;
            } else if (pick == 2u && count > 0) {
                const int at = (int)(next_input(digest) % (u32)count);
                HashTable_SetResourceByKey(keys[at],
                                           (struct ResourceLoadRequest *)&values[step % capacity]);
            } else if (count > 0) {
                const int at = (int)(next_input(digest) % (u32)count);
                HashTable_RemoveResourceByKey((s32)keys[at]);
                keys[at] = keys[--count];
            }
        }
        const CacheHashEntry *table = (const CacheHashEntry *)g_resourceHashBuckets;
        for (u32 i = 0; i < g_resourceHashSlotCount; i++) {
            digest_int(digest, table[i].key);
            digest_int(digest, table[i].index);
            digest_int(digest, table[i].value == NULL
                                   ? -1
                                   : (int64_t)((const char *)table[i].value - values));
            digest_int(digest, table[i].next == NULL
                                   ? -1
                                   : (int64_t)((const CacheHashEntry *)table[i].next - table));
        }
    }
}

typedef struct Node {
    void *previous;
    void *next;
} Node;

static void list_scenario(Digest *digest) {
    Node nodes[BLOCKS];
    int linked[BLOCKS] = {0};
    IntrusiveList list;
    memset(nodes, digest->poison, sizeof nodes);
    memset(&list, digest->poison, sizeof list);
    Com_RngReseed(digest->state);
    List_InitializeIntrusive(&list, (s32)offsetof(Node, previous), (s32)offsetof(Node, next));
    for (int step = 0; step < 800; step++) {
        const int at = (int)(next_input(digest) % BLOCKS);
        const uint32_t how = next_input(digest) % 3u;
        if (!linked[at]) {
            if (how == 0u) {
                List_PrependIntrusive(&list, &nodes[at]);
            } else {
                List_AppendIntrusive(&list, &nodes[at]);
            }
            linked[at] = 1;
        } else if (how == 0u) {
            List_RemoveIntrusive(&list, &nodes[at]);
            linked[at] = 0;
        } else if (how == 1u) {
            List_MoveIntrusiveToHead(&list, &nodes[at]);
        } else {
            List_MoveIntrusiveToTail(&list, &nodes[at]);
        }
        digest_int(digest, list.count);
        for (const Node *node = list.head; node != NULL; node = node->next) {
            digest_int(digest, node - nodes);
        }
        const Node *drawn = List_CountIntrusiveNodes(&list);
        digest_int(digest, drawn == NULL ? -1 : drawn - nodes);
    }
}

/* Loads, uses, frames, evictions under pressure and the final drain, with the heap compaction
 * moving blocks. */
static void cache_scenario(Digest *digest) {
    CMemEntry *nodes[BLOCKS] = {0};
    start_heap(digest);
    Cache_InitializeResourceCache(0, 0);
    for (int step = 0; step < 160; step++) {
        const int slot = (int)(next_input(digest) % BLOCKS);
        const s32 bytes = request_bytes(digest);
        struct CacheResourceBlockView *block = Cache_AllocateResource(0, bytes, 0, NULL);
        digest_int(digest, block != NULL);
        if (block != NULL) {
            nodes[slot] = (CMemEntry *)block;
            digest_offset(digest, nodes[slot]->resource);
            Cache_UnlockResource(NULL, (CacheResourceNode *)block);
        }
        if (nodes[slot] != NULL && nodes[slot]->flags != 0 && step % 3 == 0) {
            Cache_TouchResource(NULL, nodes[slot]);
        }
        Cache_RunCompactionPasses(0);
        if (step % 11 == 0) {
            digest_int(digest, Cache_EvictResource(0, 2, step % 2));
        }
        digest_int(digest, Cache_GetResourceEntryCount());
        digest_heap(digest);
    }
    Cache_DrainAndCompactResources(0);
    digest_int(digest, Cache_GetResourceEntryCount());
    digest_heap(digest);
}

static const DeterminismCase k_cases[] = {
    CASE(heap_scenario, "the heap lays out one way"),
    CASE(hash_scenario, "the hash table fills one way"),
    CASE(list_scenario, "the intrusive list orders one way"),
    CASE(cache_scenario, "the resource cache lays out one way"),
};

int main(int argc, char **argv) {
    return determinism_main(argc, argv, k_cases, COUNT_OF(k_cases));
}
