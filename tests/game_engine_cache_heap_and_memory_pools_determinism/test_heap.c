/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game heap over arenas of the test's own: layout, alignment, placement from both ends and at
 * an address, fragmentation, exhaustion, the reset, and a long churn that must repeat bit for bit
 * over differently poisoned arenas. After every step the block chain and the free list are walked
 * and checked against each other. */
#include <stdint.h>
#include <string.h>

#include "TYPES.H"
#include "UTIL/HEAP.H"
#include "test_check.h"

#define CHECK(x) Test_Check((x), #x)

enum {
    HEADER = (int)sizeof(HeapArenaBlock),
    ARENA_BYTES = 32768,
    GUARD_BYTES = 64,
    SLOTS = 96,
    CHURN_STEPS = 2500,
    LIVE_MAX = 512
};

typedef struct Arena {
    _Alignas(16) unsigned char bytes[ARENA_BYTES + GUARD_BYTES];
    struct Heap heap;
    int pad;
    int size;
} Arena;

static Arena s_first;
static Arena s_second;

static int rounded(int request) {
    return (request + HEADER + 15) / 16 * 16;
}

/* The bytes the heap may use: from the first 16 byte boundary, rounded down to 16. */
static int usable(const Arena *arena) {
    const int skipped = (16 - arena->pad % 16) % 16;
    return (arena->size - skipped) / 16 * 16;
}

static unsigned char *base_of(Arena *arena) {
    return (unsigned char *)arena->heap.first;
}

static void arena_start(Arena *arena, int fill, int pad, int size) {
    memset(arena->bytes, fill, sizeof arena->bytes);
    arena->pad = pad;
    arena->size = size;
    Heap_InitializeArena(&arena->heap, (char *)arena->bytes + pad, size);
}

static int offset_of(Arena *arena, const void *pointer) {
    return (int)((const unsigned char *)pointer - base_of(arena));
}

static uint64_t mix(uint64_t digest, uint64_t value) {
    return (digest ^ value) * 0x100000001B3ULL;
}

/* Walks every block in address order and the free list beside it. Returns a digest of the whole
 * layout. */
static uint64_t verify(Arena *arena) {
    unsigned char *const end = base_of(arena) + usable(arena);
    HeapArenaBlock *block = arena->heap.first;
    HeapArenaBlock *previous = NULL;
    HeapArenaBlock *freeBlock = arena->heap.free;
    HeapArenaBlock *lastFree = NULL;
    uint64_t digest = 0xCBF29CE484222325ULL;
    s32 total = 0;
    s32 reported = -1;
    u32 largest = 0;
    u32 reportedLargest = 1;

    while (block != NULL) {
        CHECK((uintptr_t)block % 16 == 0);
        CHECK(block->prev_phys == previous);
        CHECK(block->offset >= HEADER && block->offset % 16 == 0);
        CHECK(block->size >= 0 && block->size % 16 == 0);
        unsigned char *after = (unsigned char *)block + block->offset + block->size;
        CHECK(after == (block->next_phys != NULL ? (unsigned char *)block->next_phys : end));
        if (block->size != 0) {
            CHECK(freeBlock == block);
            CHECK(block->prev == lastFree);
            lastFree = block;
            freeBlock = block->next;
            total += block->size;
            if ((u32)block->size > largest) {
                largest = (u32)block->size;
            }
        }
        digest = mix(digest, (uint64_t)offset_of(arena, block));
        digest = mix(digest, (uint64_t)block->offset);
        digest = mix(digest, (uint64_t)block->size);
        previous = block;
        block = block->next_phys;
    }
    CHECK(freeBlock == NULL);
    CHECK(arena->heap.last == lastFree);
    Heap_GetFreeByteCounts(&arena->heap, &reported, &reportedLargest);
    CHECK(reported == total && reportedLargest == largest);
    for (int i = ARENA_BYTES; i < ARENA_BYTES + GUARD_BYTES; i++) {
        CHECK(arena->bytes[i] == arena->bytes[ARENA_BYTES]);
    }
    return digest;
}

static void check_pristine(Arena *arena) {
    HeapArenaBlock *block = arena->heap.first;
    verify(arena);
    CHECK(arena->heap.free == block && arena->heap.last == block);
    CHECK(block->next_phys == NULL && block->next == NULL && block->prev == NULL);
    CHECK(block->offset == HEADER && block->size == usable(arena) - HEADER);
}

static void test_initial_layout(void) {
    static const int sizes[] = {HEADER + 16, HEADER + 31, 256, 4096, 4097, ARENA_BYTES - 16};
    for (int pad = 0; pad < 16; pad++) {
        for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
            /* The range must still hold one header after the alignment skip. */
            const int size = sizes[i] + 16;
            arena_start(&s_first, 0xA5, pad, size);
            CHECK(s_first.heap.start == s_first.bytes + pad);
            CHECK(s_first.heap.end == s_first.bytes + pad + size);
            CHECK(base_of(&s_first) == s_first.bytes + (size_t)((pad + 15) / 16) * 16);
            check_pristine(&s_first);
        }
    }
    /* A range of exactly one header holds no free block. */
    arena_start(&s_first, 0xA5, 0, HEADER);
    CHECK(s_first.heap.free == NULL && s_first.heap.last == NULL);
    CHECK(Heap_AllocateFromFront(&s_first.heap, 0) == NULL);
    CHECK(Heap_AllocateFromBack(&s_first.heap, 0) == NULL);
    CHECK(Heap_AllocateAtAddress(&s_first.heap, s_first.bytes + HEADER, 0) == NULL);
    verify(&s_first);
}

static void test_sizes_and_alignment(void) {
    static const int requests[] = {0,  1,  15, 16, 17,  31,  32,   33,  47,
                                   48, 49, 63, 64, 255, 256, 1000, 4096};
    enum { COUNT = sizeof requests / sizeof requests[0] };
    void *live[COUNT * 2];

    arena_start(&s_first, 0x5A, 0, ARENA_BYTES);
    for (int i = 0; i < COUNT * 2; i++) {
        const int request = requests[i % COUNT];
        live[i] = i < COUNT ? Heap_AllocateFromFront(&s_first.heap, request)
                            : Heap_AllocateFromBack(&s_first.heap, request);
        CHECK(live[i] != NULL && (uintptr_t)live[i] % 16 == 0);
        const HeapArenaBlock *header = (const HeapArenaBlock *)((unsigned char *)live[i] - HEADER);
        CHECK(header->offset == rounded(request) && header->size >= 0);
        memset(live[i], i + 1, (size_t)request);
        verify(&s_first);
    }
    for (int i = 0; i < COUNT * 2; i++) {
        const unsigned char *payload = live[i];
        for (int byte = 0; byte < requests[i % COUNT]; byte++) {
            CHECK(payload[byte] == i + 1);
        }
        (void)Heap_FreeAllocation(&s_first.heap, live[i]);
        verify(&s_first);
    }
    check_pristine(&s_first);
}

static void test_placement(void) {
    arena_start(&s_first, 0xA5, 0, 4096);
    unsigned char *const base = base_of(&s_first);
    void *front = Heap_AllocateFromFront(&s_first.heap, 64);
    void *next = Heap_AllocateFromFront(&s_first.heap, 1);
    void *back = Heap_AllocateFromBack(&s_first.heap, 64);
    CHECK(front == base + HEADER + HEADER);
    CHECK(next == base + HEADER + rounded(64) + HEADER);
    CHECK(back == base + 4096 - rounded(64) + HEADER);
    verify(&s_first);

    /* Freeing returns the merged free span less one header. */
    CHECK(Heap_FreeAllocation(&s_first.heap, back) ==
          4096 - HEADER - rounded(64) - rounded(1) - HEADER);
    (void)Heap_FreeAllocation(&s_first.heap, front);
    CHECK(Heap_FreeAllocation(&s_first.heap, next) == 4096 - HEADER - HEADER);
    check_pristine(&s_first);
}

static void test_fragmentation(void) {
    enum { BLOCKS = 24 };
    const int step = rounded(64);
    void *live[BLOCKS];
    s32 total = 0;
    u32 largest = 0;

    arena_start(&s_first, 0xA5, 0, 8192);
    for (int i = 0; i < BLOCKS; i++) {
        live[i] = Heap_AllocateFromFront(&s_first.heap, 64);
        CHECK(live[i] != NULL);
    }
    const int tail = usable(&s_first) - HEADER - BLOCKS * step;
    for (int i = 0; i < BLOCKS; i += 2) {
        (void)Heap_FreeAllocation(&s_first.heap, live[i]);
        verify(&s_first);
    }
    Heap_GetFreeByteCounts(&s_first.heap, &total, &largest);
    CHECK(total == BLOCKS / 2 * step + tail && largest == (u32)tail);

    /* A request wider than a hole skips the holes. One that fits takes the lowest hole from the
     * front. */
    void *wide = Heap_AllocateFromFront(&s_first.heap, step);
    CHECK(wide == (unsigned char *)live[BLOCKS - 1] + step);
    void *low = Heap_AllocateFromFront(&s_first.heap, 64);
    CHECK(low == live[0]);
    /* From the back the highest free span that fits is carved from its end. */
    void *high = Heap_AllocateFromBack(&s_first.heap, 64);
    CHECK(high == base_of(&s_first) + usable(&s_first) - step + HEADER);
    verify(&s_first);

    (void)Heap_FreeAllocation(&s_first.heap, wide);
    (void)Heap_FreeAllocation(&s_first.heap, low);
    (void)Heap_FreeAllocation(&s_first.heap, high);
    for (int i = BLOCKS - 1; i > 0; i -= 2) {
        (void)Heap_FreeAllocation(&s_first.heap, live[i]);
        verify(&s_first);
    }
    check_pristine(&s_first);
}

/* Fills the heap from the front, the back or both in turn, then empties it in one of three orders.
 */
static void test_exhaustion(void) {
    static void *live[LIVE_MAX];
    const int step = rounded(16);

    for (int side = 0; side < 3; side++) {
        for (int order = 0; order < 3; order++) {
            arena_start(&s_first, 0x5A, 0, 8192);
            const int expected = (usable(&s_first) - HEADER) / step;
            CHECK(expected <= LIVE_MAX);
            int count = 0;
            for (;;) {
                const int back = side == 1 || (side == 2 && count % 2 != 0);
                void *got = back ? Heap_AllocateFromBack(&s_first.heap, 16)
                                 : Heap_AllocateFromFront(&s_first.heap, 16);
                if (got == NULL) {
                    break;
                }
                CHECK(count < expected);
                live[count++] = got;
            }
            CHECK(count == expected);
            CHECK(Heap_AllocateFromFront(&s_first.heap, 16) == NULL);
            CHECK(Heap_AllocateFromBack(&s_first.heap, 16) == NULL);
            verify(&s_first);
            for (int i = 0; i < count; i++) {
                /* 37 is coprime to every count used here, so the third order visits each block
                 * once. */
                const int index = order == 0 ? i : order == 1 ? count - 1 - i : (i * 37) % count;
                CHECK(live[index] != NULL);
                (void)Heap_FreeAllocation(&s_first.heap, live[index]);
                live[index] = NULL;
                verify(&s_first);
            }
            check_pristine(&s_first);
        }
    }

    /* The exact fit takes the whole arena, and one byte more takes nothing. */
    arena_start(&s_first, 0xA5, 0, 4096);
    const int most = 4096 - HEADER - HEADER;
    CHECK(Heap_AllocateFromFront(&s_first.heap, most + 1) == NULL);
    CHECK(Heap_AllocateFromBack(&s_first.heap, most + 1) == NULL);
    check_pristine(&s_first);
    for (int back = 0; back < 2; back++) {
        void *all = back ? Heap_AllocateFromBack(&s_first.heap, most)
                         : Heap_AllocateFromFront(&s_first.heap, most);
        CHECK(all != NULL && s_first.heap.free == NULL && s_first.heap.last == NULL);
        CHECK(Heap_AllocateFromFront(&s_first.heap, 0) == NULL);
        verify(&s_first);
        (void)Heap_FreeAllocation(&s_first.heap, all);
        check_pristine(&s_first);
    }
}

static void test_allocate_at_address(void) {
    arena_start(&s_first, 0x5A, 0, 4096);
    unsigned char *const base = base_of(&s_first);
    unsigned char *const middle = base + 1024;
    unsigned char *const bottom = base + HEADER + HEADER;
    unsigned char *const top = base + 4096 - rounded(64) + HEADER;

    CHECK(Heap_AllocateAtAddress(&s_first.heap, middle, 64) == middle);
    verify(&s_first);
    const uint64_t before = verify(&s_first);
    /* Overlapping the block, its header, the anchor or the end of the arena is refused and changes
     * nothing. */
    CHECK(Heap_AllocateAtAddress(&s_first.heap, middle, 64) == NULL);
    CHECK(Heap_AllocateAtAddress(&s_first.heap, middle - 64, 64) == NULL);
    CHECK(Heap_AllocateAtAddress(&s_first.heap, middle + 64, 16) == NULL);
    CHECK(Heap_AllocateAtAddress(&s_first.heap, base + HEADER, 16) == NULL);
    CHECK(Heap_AllocateAtAddress(&s_first.heap, top + 16, 64) == NULL);
    CHECK(verify(&s_first) == before);

    CHECK(Heap_AllocateAtAddress(&s_first.heap, bottom, 32) == bottom);
    verify(&s_first);
    CHECK(Heap_AllocateAtAddress(&s_first.heap, top, 64) == top);
    verify(&s_first);
    /* A block that fills the gap between two others exactly. */
    unsigned char *const gap = bottom + rounded(32);
    const int gapRequest = (int)(middle - HEADER - (gap - HEADER)) - HEADER;
    CHECK(Heap_AllocateAtAddress(&s_first.heap, gap, gapRequest) == gap);
    verify(&s_first);

    (void)Heap_FreeAllocation(&s_first.heap, middle);
    verify(&s_first);
    (void)Heap_FreeAllocation(&s_first.heap, bottom);
    verify(&s_first);
    (void)Heap_FreeAllocation(&s_first.heap, top);
    verify(&s_first);
    (void)Heap_FreeAllocation(&s_first.heap, gap);
    check_pristine(&s_first);
}

/* The reset folds every block into the first, over and over, and each round lays out the same. */
static void test_reset_cycles(void) {
    uint64_t firstRound = 0;
    arena_start(&s_first, 0xA5, 0, 8192);
    Heap_CoalesceEmptyPhysicalBlocks(&s_first.heap);
    check_pristine(&s_first);
    for (int cycle = 0; cycle < 50; cycle++) {
        void *live[12];
        for (int i = 0; i < 12; i++) {
            live[i] = i % 3 == 0 ? Heap_AllocateFromBack(&s_first.heap, 40 * i)
                                 : Heap_AllocateFromFront(&s_first.heap, 40 * i);
            CHECK(live[i] != NULL);
        }
        (void)Heap_FreeAllocation(&s_first.heap, live[1]);
        (void)Heap_FreeAllocation(&s_first.heap, live[6]);
        const uint64_t digest = verify(&s_first);
        if (cycle == 0) {
            firstRound = digest;
        }
        CHECK(digest == firstRound);
        Heap_CoalesceEmptyPhysicalBlocks(&s_first.heap);
        check_pristine(&s_first);
    }
    /* Initialising again over used memory gives the same empty heap. */
    CHECK(Heap_AllocateFromFront(&s_first.heap, 500) != NULL);
    Heap_InitializeArena(&s_first.heap, (char *)s_first.bytes, 8192);
    check_pristine(&s_first);
}

static uint32_t next_random(uint32_t *state) {
    uint32_t value = *state;
    value ^= value << 13U;
    value ^= value >> 17U;
    value ^= value << 5U;
    *state = value;
    return value;
}

static uint64_t churn(Arena *arena, int fill) {
    void *live[SLOTS] = {0};
    int size[SLOTS] = {0};
    uint32_t state = 0x1234567U;
    uint64_t digest = 0;
    int failures = 0;

    arena_start(arena, fill, 0, ARENA_BYTES);
    for (int step = 0; step < CHURN_STEPS; step++) {
        const int slot = (int)(next_random(&state) % SLOTS);
        if (live[slot] == NULL) {
            const uint32_t pick = next_random(&state);
            const int request = (int)(pick % 8 == 0 ? pick % 3000 : pick % 400);
            const int back = (pick >> 20U) % 4 == 0;
            live[slot] = back ? Heap_AllocateFromBack(&arena->heap, request)
                              : Heap_AllocateFromFront(&arena->heap, request);
            if (live[slot] == NULL) {
                failures++;
                digest = mix(digest, 0xFFFFFFFFU);
            } else {
                size[slot] = request;
                memset(live[slot], slot + 1, (size_t)request);
                digest = mix(digest, (uint64_t)offset_of(arena, live[slot]));
            }
        } else {
            const unsigned char *payload = live[slot];
            for (int byte = 0; byte < size[slot]; byte++) {
                CHECK(payload[byte] == slot + 1);
            }
            digest = mix(digest, (uint64_t)Heap_FreeAllocation(&arena->heap, live[slot]));
            live[slot] = NULL;
        }
        digest = mix(digest, verify(arena));
    }
    /* The run is only worth its name when the heap filled up on the way. */
    CHECK(failures > 0);
    for (int slot = 0; slot < SLOTS; slot++) {
        if (live[slot] != NULL) {
            (void)Heap_FreeAllocation(&arena->heap, live[slot]);
        }
    }
    check_pristine(arena);
    return digest;
}

static void test_poisoned_runs_match(void) {
    CHECK(churn(&s_first, 0xA5) == churn(&s_second, 0x5A));
}

int main(void) {
    test_initial_layout();
    test_sizes_and_alignment();
    test_placement();
    test_fragmentation();
    test_exhaustion();
    test_allocate_at_address();
    test_reset_cycles();
    test_poisoned_runs_match();
    puts("memory heap: all checks passed");
    return 0;
}
