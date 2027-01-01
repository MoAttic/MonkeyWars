/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Each scenario runs over several fresh runs that differ only in the bytes memory held before.
 * Their digests must be the same bit for bit, for every level size and tick rate. Only a scenario
 * that reads the tick rate runs at each one: the others would repeat the same run. */
#include "harness.h"
#include "test_check.h"

#include <stdlib.h>
#include <string.h>

enum { MAX_BLOCKS = 256, STACK_POISON = 16384 };

static void *s_blocks[MAX_BLOCKS];
static int s_blockCount;

void Run_Bytes(Run *run, const void *data, size_t size) {
    const uint8_t *bytes = data;
    size_t i;

    for (i = 0; i < size; i++) {
        run->digest = (run->digest ^ bytes[i]) * UINT64_C(0x100000001b3);
    }
}

void Run_Value(Run *run, int64_t value) {
    Run_Bytes(run, &value, sizeof value);
}

void Run_Float(Run *run, float value) {
    Run_Bytes(run, &value, sizeof value);
}

void Run_Offset(Run *run, const void *pointer, const void *base, size_t size) {
    int64_t offset = -1;

    if (pointer != NULL) {
        uintptr_t at = (uintptr_t)pointer;
        uintptr_t start = (uintptr_t)base;

        Test_Check(at >= start && at - start < size, "a pointer stays inside its block");
        offset = (int64_t)(at - start);
    }
    Run_Value(run, offset);
}

void *Run_Alloc(Run *run, size_t size) {
    void *block = malloc(size);

    Test_Check(block != NULL && s_blockCount < MAX_BLOCKS, "the run has memory");
    memset(block, run->poison, size);
    s_blocks[s_blockCount++] = block;
    return block;
}

void Run_Release(void) {
    while (s_blockCount > 0) {
        free(s_blocks[--s_blockCount]);
    }
}

void *Run_Pack(Run *run, int count, const void *const *sections, const size_t *sizes) {
    uint32_t total = (uint32_t)(((size_t)count + 2U) * sizeof(uint32_t));
    uint32_t offsets[16];
    uint32_t *words;
    int i;

    Test_Check(count > 0 && count <= 16, "a test pack has at most sixteen sections");
    for (i = 0; i < count; i++) {
        total = (total + 7U) & ~7U;
        offsets[i] = total;
        total += (uint32_t)sizes[i];
    }
    words = Run_Alloc(run, total);
    memset(words, 0, total);
    words[0] = (uint32_t)count;
    for (i = 0; i < count; i++) {
        words[1 + i] = offsets[i];
        if (sizes[i] != 0) {
            memcpy((uint8_t *)words + offsets[i], sections[i], sizes[i]);
        }
    }
    words[1 + count] = total;
    return words;
}

int Variant_Count(const Variant *variant, int limit) {
    return 1 + (int)(((int64_t)variant->width + variant->height - 2) % limit);
}

/* Leaves the poison where the next call puts its locals. */
__attribute__((noinline)) static void poison_stack(uint8_t poison) {
    volatile uint8_t area[STACK_POISON];
    size_t i;

    for (i = 0; i < sizeof area; i++) {
        area[i] = poison;
    }
}

static uint64_t run_once(void (*scenario)(Run *), const Variant *variant, uint8_t poison) {
    Run run = {.poison = poison, .digest = UINT64_C(0xcbf29ce484222325), .variant = *variant};

    poison_stack(poison);
    scenario(&run);
    Run_Release();
    return run.digest;
}

int main(void) {
    static const struct {
        const char *name;
        void (*run)(Run *);
        bool rated; /* it reads the tick rate */
    } scenarios[] = {
        {"geometry", Geometry_Scenario, false},
        {"actors", Actor_Scenario, false},
        {"definitions", Definitions_Scenario, true},
        {"state", State_Scenario, false},
    };
    static const int32_t sizes[LEVEL_SIZES][2] = {
        {1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    static const int32_t rates[] = {1, 37, 60, 984};
    /* The last run repeats the first, so a run also answers for the state the runs before it left.
     */
    static const uint8_t poisons[] = {0x00, 0xA5, 0xFF, 0x7F, 0x00};
    size_t s;
    size_t v;
    size_t r;
    size_t p;

    for (s = 0; s < sizeof scenarios / sizeof scenarios[0]; s++) {
        uint64_t perSize[sizeof sizes / sizeof sizes[0]];

        for (v = 0; v < sizeof sizes / sizeof sizes[0]; v++) {
            const size_t rateCount = scenarios[s].rated ? sizeof rates / sizeof rates[0] : 1u;

            for (r = 0; r < rateCount; r++) {
                const Variant variant = {sizes[v][0], sizes[v][1], rates[r], (int32_t)v};
                const uint64_t first = run_once(scenarios[s].run, &variant, poisons[0]);

                for (p = 1; p < sizeof poisons; p++) {
                    if (run_once(scenarios[s].run, &variant, poisons[p]) != first) {
                        (void)fprintf(stderr, "%s %dx%d at %d Hz, poison %#x\n", scenarios[s].name,
                                      (int)variant.width, (int)variant.height, (int)variant.hz,
                                      (unsigned)poisons[p]);
                        Test_Check(false, "a fresh run gives the same digest");
                    }
                }
                if (r == 0) {
                    perSize[v] = first;
                }
            }
        }
        /* A digest that ignored its input would pass the comparisons above. */
        for (v = 1; v < sizeof sizes / sizeof sizes[0]; v++) {
            Test_Check(perSize[v] != perSize[0], "the digest follows the level size");
        }
        (void)printf("%s: ok\n", scenarios[s].name);
    }
    return 0;
}
