/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the engine heap, the resource key table, the intrusive lists and cache eviction,
 * over the real units. The heap is checked block by block after every step. */
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "COMMON/MANAGER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "ENGINE/CACHE_HASHTABLE.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "SYSTEM/LIST.H"
#include "UTIL/HEAP.H"
#include "test_check.h"

#include <limits.h>
#include <stdalign.h>
#include <string.h>

/* The counters beside the shipped constants, which point at the rest of the game. */
int g_resourceCacheNodeCapacity;
s32 g_resourceHashBucketCount;
u32 g_resourceHashSlotCount;
struct Manager g_resourceRequestManager;

extern void HashTable_SetResourceByKey(u32 key, struct ResourceLoadRequest *value);
extern void Cache_InitializeResourceCache(s32 unused, s32 count);
extern void Cache_RunCompactionPasses(s32 unused);
extern struct CacheResourceBlockView *Cache_AllocateResource(s32 unused, s32 bytes, u32 flags,
                                                             void *context);
extern void Cache_UnlockResource(void *unused, CacheResourceNode *resource);

enum {
    ALIGNMENT = 16,
    HEADER = (int)sizeof(HeapArenaBlock),
    ARENA_BYTES = 65536,
    ARENA_FREE = ARENA_BYTES - HEADER,
    CHURN_SLOTS = 48,
    CHURN_STEPS = 4000,
    TABLE_CAPACITY = 16,
    CACHE_HEAP_BYTES = 1048576,
    CACHE_BLOCK_BYTES = 16384
};

static alignas(16) char s_arena[ARENA_BYTES + ALIGNMENT];
static alignas(16) char s_cache_heap[CACHE_HEAP_BYTES];
static u32 s_random;

/* The seams outside the units: the random draw, the memory size, the block move, the clip cache and
 * the fatal stop. */
u32 Graphu64_NextRandom(void) {
    return s_random++;
}

u32 Defs_GetMemorySize(void) {
    return 0x800000;
}

void Defs_MoveMemory(u8 *destination, u8 *source, s32 bytes) {
    memmove(destination, source, (size_t)bytes);
}

void Anim_ClipDropNode(const void *node) {
    (void)node;
}

_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}

static u32 draw(u32 *state) {
    *state = *state * 1664525U + 1013904223U;
    return *state >> 8U;
}

/** Walks every block and the free list, and returns the free bytes. */
static s32 check_heap(const struct Heap *heap, const char *step) {
    const HeapArenaBlock *block = heap->first;
    const HeapArenaBlock *free_block = heap->free;
    const HeapArenaBlock *free_last = NULL;
    const HeapArenaBlock *physical_last = NULL;
    s32 total = 0;
    while (block != NULL) {
        Test_Check(block->prev_phys == physical_last, step);
        Test_Check(block->offset >= HEADER && block->offset % ALIGNMENT == 0 && block->size >= 0,
                   step);
        const char *end = (const char *)block + block->offset + block->size;
        Test_Check(block->next_phys != NULL ? end == (const char *)block->next_phys
                                            : end == (const char *)heap->end,
                   step);
        if (block->size != 0) {
            Test_Check(free_block == block && block->prev == free_last, step);
            free_last = block;
            free_block = block->next;
            total += block->size;
        }
        physical_last = block;
        block = block->next_phys;
    }
    Test_Check(free_block == NULL && heap->last == free_last, step);
    s32 counted;
    u32 largest;
    Heap_GetFreeByteCounts((void *)heap, &counted, &largest);
    Test_Check(counted == total && largest <= (u32)total, step);
    return total;
}

static void test_heap_sizes(void) {
    struct Heap heap;
    Heap_InitializeArena(&heap, s_arena, ARENA_BYTES);
    Test_Check(check_heap(&heap, "a new heap is one free block") == ARENA_FREE,
               "all but the anchor is free");

    void *empty = Heap_AllocateFromFront((void *)&heap, 0);
    void *one = Heap_AllocateFromFront((void *)&heap, 1);
    void *edge = Heap_AllocateFromFront((void *)&heap, ALIGNMENT);
    void *over = Heap_AllocateFromBack((void *)&heap, ALIGNMENT + 1);
    Test_Check(empty != NULL && one != NULL && edge != NULL && over != NULL,
               "small sizes are given out");
    Test_Check((uintptr_t)empty % ALIGNMENT == 0 && (uintptr_t)one % ALIGNMENT == 0 &&
                   (uintptr_t)edge % ALIGNMENT == 0 && (uintptr_t)over % ALIGNMENT == 0,
               "every payload is aligned");
    Test_Check((char *)one - (char *)empty == HEADER, "a request of no bytes takes a header only");
    Test_Check((char *)edge - (char *)one == HEADER + ALIGNMENT, "one byte takes one unit");
    Test_Check(check_heap(&heap, "small blocks keep the heap whole") ==
                   ARENA_FREE - 4 * HEADER - 4 * ALIGNMENT,
               "sizes round up to the unit");

    s32 total;
    u32 largest;
    Heap_GetFreeByteCounts((void *)&heap, &total, &largest);
    Test_Check(Heap_AllocateFromFront((void *)&heap, (s32)largest - HEADER + 1) == NULL &&
                   Heap_AllocateFromBack((void *)&heap, (s32)largest - HEADER + 1) == NULL,
               "one byte past the largest block is refused");
    Test_Check(Heap_AllocateFromFront((void *)&heap, ARENA_BYTES * 2) == NULL &&
                   Heap_AllocateFromBack((void *)&heap, INT_MAX - HEADER - ALIGNMENT) == NULL,
               "more than the heap is refused");
    Test_Check(check_heap(&heap, "refusals change nothing") == total,
               "no bytes are lost to a refusal");

    void *exact = Heap_AllocateFromFront((void *)&heap, (s32)largest - HEADER);
    Test_Check(exact != NULL && check_heap(&heap, "an exact fit empties the free list") == 0 &&
                   heap.free == NULL,
               "an exact fit takes all");
    Test_Check(Heap_AllocateFromFront((void *)&heap, 0) == NULL &&
                   Heap_AllocateFromBack((void *)&heap, 0) == NULL,
               "a full heap refuses a request of no bytes");

    Heap_FreeAllocation((void *)&heap, one);
    Test_Check(check_heap(&heap, "a hole joins the free list") == HEADER + ALIGNMENT,
               "the hole has its full size");
    Test_Check(Heap_AllocateFromBack((void *)&heap, ALIGNMENT) == one,
               "an exact hole is taken again");

    Heap_CoalesceEmptyPhysicalBlocks((void *)&heap);
    Test_Check(check_heap(&heap, "a reset leaves one block") == ARENA_FREE,
               "a reset gives all bytes back");

    /* the start is not aligned: the first block moves up to the next unit */
    Heap_InitializeArena(&heap, s_arena + 1, ARENA_BYTES);
    Test_Check((char *)heap.first == s_arena + ALIGNMENT, "an odd start is aligned up");
    heap.end = (char *)heap.first + ((HeapArenaBlock *)heap.first)->offset +
               ((HeapArenaBlock *)heap.first)->size;
    Test_Check((char *)heap.end <= s_arena + 1 + ARENA_BYTES, "the block stays inside the range");
    check_heap(&heap, "an odd start gives a whole heap");

    Heap_InitializeArena(&heap, s_arena, HEADER);
    Test_Check(heap.free == NULL && heap.last == NULL, "a range of one header has nothing free");
    Test_Check(Heap_AllocateFromFront((void *)&heap, 0) == NULL,
               "a heap with nothing free gives nothing");
    Test_Check(Heap_AllocateAtAddress((void *)&heap, s_arena + HEADER, 0) == NULL,
               "nor at an address");
}

static void test_heap_at_address(void) {
    struct Heap heap;
    Heap_InitializeArena(&heap, s_arena, ARENA_BYTES);
    char *middle = s_arena + 4096;
    Test_Check(Heap_AllocateAtAddress((void *)&heap, s_arena + HEADER, 16) == NULL,
               "the anchor is not free");
    Test_Check(Heap_AllocateAtAddress((void *)&heap, s_arena + ARENA_BYTES, 16) == NULL,
               "past the end is not free");
    Test_Check(Heap_AllocateAtAddress((void *)&heap, middle, ARENA_BYTES) == NULL,
               "a block may not cross the end");
    Test_Check(Heap_AllocateAtAddress((void *)&heap, middle, 64) == middle,
               "a free address is given out");
    check_heap(&heap, "a block in the middle splits the span");
    Test_Check(Heap_AllocateAtAddress((void *)&heap, middle, 64) == NULL,
               "a taken address is refused");
    Test_Check(Heap_AllocateAtAddress((void *)&heap, middle + 16, 0) == NULL,
               "an address inside a block is refused");
    char *first = s_arena + (ptrdiff_t)2 * HEADER;
    Test_Check(Heap_AllocateAtAddress((void *)&heap, first, 4096 - 3 * HEADER) == first,
               "a gap is filled exactly");
    check_heap(&heap, "an exact gap leaves the free list");
    char *last = s_arena + ARENA_BYTES - 32;
    Test_Check(Heap_AllocateAtAddress((void *)&heap, last, 32) == last,
               "the last bytes are given out");
    check_heap(&heap, "a block at the end keeps the lists");
    Heap_FreeAllocation((void *)&heap, middle);
    Heap_FreeAllocation((void *)&heap, last);
    Heap_FreeAllocation((void *)&heap, first);
    Test_Check(check_heap(&heap, "all blocks are free again") == ARENA_FREE, "no bytes are lost");
}

/** Random allocation from both ends and release in any order, with every payload checked before it
 * is freed. */
static void test_heap_churn(void) {
    struct Heap heap;
    unsigned char *live[CHURN_SLOTS] = {0};
    s32 bytes[CHURN_SLOTS] = {0};
    u32 state = 37;
    int refused = 0;
    Heap_InitializeArena(&heap, s_arena, ARENA_BYTES);
    for (int step = 0; step < CHURN_STEPS; step++) {
        const int slot = (int)(draw(&state) % CHURN_SLOTS);
        if (live[slot] != NULL) {
            for (s32 i = 0; i < bytes[slot]; i++) {
                Test_Check(live[slot][i] == slot, "a payload keeps its bytes");
            }
            Heap_FreeAllocation((void *)&heap, live[slot]);
            live[slot] = NULL;
        } else {
            bytes[slot] = (s32)(draw(&state) % 3000);
            live[slot] = draw(&state) % 2 != 0 ? Heap_AllocateFromBack((void *)&heap, bytes[slot])
                                               : Heap_AllocateFromFront((void *)&heap, bytes[slot]);
            if (live[slot] == NULL) {
                refused++;
            } else {
                memset(live[slot], slot, (size_t)bytes[slot]);
            }
        }
        check_heap(&heap, "churn keeps the heap whole");
    }
    Test_Check(refused > 0, "the churn fills the heap");
    for (int slot = 0; slot < CHURN_SLOTS; slot++) {
        if (live[slot] != NULL) {
            Heap_FreeAllocation((void *)&heap, live[slot]);
        }
    }
    Test_Check(check_heap(&heap, "the churn ends empty") == ARENA_FREE, "the churn loses no bytes");
}

static u32 home_slot(u32 key) {
    return ((key << 5U) ^ (key >> 1U) ^ (key >> 9U) ^ (key >> 17U)) & g_resourceHashEvenIndexMask;
}

static void *find_key(u32 key) {
    const CacheHashEntry *entry = (const CacheHashEntry *)g_resourceHashBuckets + home_slot(key);
    u32 steps = 0;
    while (entry != NULL && steps++ <= g_resourceHashSlotCount) {
        if (entry->value != NULL && entry->key == key) {
            return entry->value;
        }
        entry = entry->next;
    }
    Test_Check(entry == NULL, "a chain has an end");
    return NULL;
}

static int used_slots(void) {
    const CacheHashEntry *entries = g_resourceHashBuckets;
    int used = 0;
    for (u32 i = 0; i < g_resourceHashSlotCount; i++) {
        used += entries[i].value != NULL;
    }
    return used;
}

static void test_table_sizes(void) {
    static const struct {
        s32 asked;
        u32 half;
    } rows[] = {{0, 2}, {1, 1}, {2, 2}, {3, 4}, {255, 256}, {256, 256}, {257, 512}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        Heap_InitializeArena(&g_runtimeHeap, s_arena, ARENA_BYTES);
        HashTable_InitializeResourceTable(rows[i].asked);
        Test_Check((u32)g_resourceHashBucketCount == rows[i].half &&
                       g_resourceHashSlotCount == 2 * rows[i].half,
                   "a capacity rounds up to a power of two");
        Test_Check(g_resourceHashIndexMask == g_resourceHashSlotCount - 1 &&
                       g_resourceHashEvenIndexMask == g_resourceHashSlotCount - 2,
                   "the masks follow the size");
    }
}

/** The table against a plain array of what it holds: full chains of one home slot, removal in every
 * place and reuse. */
static void test_hash_collisions(void) {
    Heap_InitializeArena(&g_runtimeHeap, s_arena, ARENA_BYTES);
    HashTable_InitializeResourceTable(TABLE_CAPACITY);
    Test_Check(g_resourceHashSlotCount == 2 * TABLE_CAPACITY && used_slots() == 0,
               "a new table is empty");
    Test_Check(find_key(0) == NULL && find_key(UINT_MAX) == NULL, "an empty table finds nothing");
    HashTable_RemoveResourceByKey(0);
    HashTable_RemoveResourceByKey(-1);
    Test_Check(used_slots() == 0, "removing from an empty table changes nothing");

    u32 keys[2 * TABLE_CAPACITY];
    int colliding = 0;
    for (u32 key = 1; colliding < TABLE_CAPACITY; key++) {
        if (home_slot(key) == home_slot(1)) {
            keys[colliding++] = key;
        }
    }
    /* the other keys share the last home slot, so two chains run through the odd slots */
    for (u32 key = UINT_MAX; colliding < 2 * TABLE_CAPACITY; key--) {
        if (home_slot(key) == g_resourceHashEvenIndexMask) {
            keys[colliding++] = key;
        }
    }

    static int values[2 * TABLE_CAPACITY];
    bool held[2 * TABLE_CAPACITY] = {false};
    int count = 0;
    for (int i = 0; i < TABLE_CAPACITY; i++) {
        HashTable_SetResourceByKey(keys[i], (void *)&values[i]);
        held[i] = true;
        count++;
    }
    HashTable_SetResourceByKey(keys[TABLE_CAPACITY - 1], (void *)&values[0]);
    Test_Check(find_key(keys[TABLE_CAPACITY - 1]) == &values[0] && used_slots() == count,
               "a set of a held key replaces its value");
    HashTable_SetResourceByKey(keys[TABLE_CAPACITY - 1], (void *)&values[TABLE_CAPACITY - 1]);
    HashTable_RemoveResourceByKey((s32)keys[TABLE_CAPACITY]);
    Test_Check(used_slots() == count, "removing an unknown key changes nothing");

    u32 state = 984;
    for (int step = 0; step < 2000; step++) {
        const int i = (int)(draw(&state) % (2 * TABLE_CAPACITY));
        if (held[i]) {
            HashTable_RemoveResourceByKey((s32)keys[i]);
            HashTable_RemoveResourceByKey((s32)keys[i]);
            held[i] = false;
            count--;
        } else if (count < TABLE_CAPACITY) {
            HashTable_SetResourceByKey(keys[i], (void *)&values[i]);
            held[i] = true;
            count++;
        }
        Test_Check(used_slots() == count, "each held key has one slot");
        for (int k = 0; k < 2 * TABLE_CAPACITY; k++) {
            Test_Check(find_key(keys[k]) == (held[k] ? &values[k] : NULL),
                       "the table holds what was set");
        }
    }
}

typedef struct Node {
    struct Node *prev, *next;
    int id;
} Node;

/** Checks the order of a list in both directions. */
static void check_order(const IntrusiveList *list, const char *order, const char *step) {
    const Node *node = list->head;
    const Node *last = NULL;
    const char *expected = order;
    while (node != NULL) {
        Test_Check(*expected != '\0' && node->id == *expected - '0' && node->prev == last, step);
        last = node;
        node = node->next;
        expected++;
    }
    Test_Check(*expected == '\0' && list->tail == last && list->count == (int)strlen(order), step);
}

static void test_lists(void) {
    IntrusiveList list;
    Node nodes[5];
    for (int i = 0; i < 5; i++) {
        nodes[i].id = i;
    }
    List_InitializeIntrusive(&list, (s32)offsetof(Node, prev), (s32)offsetof(Node, next));
    check_order(&list, "", "a new list is empty");
    Test_Check(List_CountIntrusiveNodes(&list) == NULL &&
                   !List_ContainsIntrusiveNode(&list, &nodes[0]),
               "an empty list holds nothing");
    List_TraverseIntrusiveNodes(&list);

    List_AppendIntrusive(&list, &nodes[0]);
    List_MoveIntrusiveToHead(&list, &nodes[0]);
    List_MoveIntrusiveToTail(&list, &nodes[0]);
    check_order(&list, "0", "a sole node stays on a move");
    List_RemoveIntrusive(&list, &nodes[0]);
    check_order(&list, "", "removing the sole node empties the list");

    List_PrependIntrusive(&list, &nodes[1]);
    List_InsertBeforeIntrusive(&list, &nodes[1], &nodes[0]);
    List_InsertAfterIntrusive(&list, &nodes[1], &nodes[3]);
    List_InsertBeforeIntrusive(&list, &nodes[3], &nodes[2]);
    List_InsertAfterIntrusive(&list, &nodes[3], &nodes[4]);
    check_order(&list, "01234", "inserts at the ends and in the middle keep the order");

    for (u32 draw_value = 0; draw_value < 10; draw_value++) {
        s_random = draw_value;
        Test_Check(List_CountIntrusiveNodes(&list) == &nodes[draw_value % 5],
                   "a random node is inside the list");
    }
    s_random = UINT_MAX;
    Test_Check(List_CountIntrusiveNodes(&list) == &nodes[UINT_MAX % 5],
               "the largest draw is inside the list");

    List_MoveIntrusiveToHead(&list, &nodes[4]);
    check_order(&list, "40123", "the tail moves to the head");
    List_MoveIntrusiveToTail(&list, &nodes[4]);
    check_order(&list, "01234", "the head moves to the tail");
    List_RemoveIntrusive(&list, &nodes[0]);
    List_RemoveIntrusive(&list, &nodes[4]);
    List_RemoveIntrusive(&list, &nodes[2]);
    check_order(&list, "13", "head, tail and middle are removed");
    Test_Check(List_ContainsIntrusiveNode(&list, &nodes[3]) &&
                   !List_ContainsIntrusiveNode(&list, &nodes[2]),
               "a removed node is not contained");

    List_DropIntrusiveHead(&list);
    Test_Check(list.head == &nodes[3] && list.count == 1, "a dropped head leaves the next node");
    List_DropIntrusiveTail(&list);
    Test_Check(list.tail == &nodes[1] && list.count == 0, "a dropped tail steps back");
}

/** Loads many more blocks than the heap holds. Stale ones leave, and the held one keeps its bytes.
 */
static void test_eviction_churn(void) {
    Heap_InitializeArena(&g_runtimeHeap, s_cache_heap, CACHE_HEAP_BYTES);
    Cache_InitializeResourceCache(0, 0);

    CMemEntry *held = (CMemEntry *)Cache_AllocateResource(0, CACHE_BLOCK_BYTES, 0, NULL);
    Test_Check(held != NULL, "a held block is loaded");
    memset(held->resource, 0x5A, CACHE_BLOCK_BYTES);

    u32 state = 1;
    for (int i = 0; i < 300; i++) {
        const s32 bytes = CACHE_BLOCK_BYTES * (1 + (s32)(draw(&state) % 3)) / 2;
        struct CacheResourceBlockView *block = Cache_AllocateResource(0, bytes, 0, NULL);
        Test_Check(block != NULL, "stale blocks make room");
        CMemEntry *entry = (CMemEntry *)block;
        memset(entry->resource, i, (size_t)bytes);
        Cache_UnlockResource(NULL, (CacheResourceNode *)block);
        for (int frame = 0; frame < 6; frame++) {
            Cache_RunCompactionPasses(0);
        }
    }
    const unsigned char *kept = held->resource;
    for (int i = 0; i < CACHE_BLOCK_BYTES; i++) {
        Test_Check(kept[i] == 0x5A, "the held block keeps its bytes");
    }
    Test_Check(Cache_AllocateResource(0, CACHE_HEAP_BYTES, 0, NULL) == NULL,
               "a block past the heap is refused");
    Test_Check(g_resourceRecencyList.count >= 1 && kept[0] == 0x5A,
               "a refusal keeps the held block");
}

int main(void) {
    test_heap_sizes();
    test_heap_at_address();
    test_heap_churn();
    test_table_sizes();
    test_hash_collisions();
    test_lists();
    test_eviction_churn();
    return 0;
}
