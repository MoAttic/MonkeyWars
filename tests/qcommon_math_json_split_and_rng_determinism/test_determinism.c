/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The determinism matrix: every scenario runs twice on fresh memory filled with 0xA5 and then 0x5A.
 * Equal inputs give equal digests, distinct inputs distinct ones. */
#include <stdio.h>
#include <stdlib.h>

#include "suite.h"

unsigned char Suite_Poison;

#ifdef SUITE_WRAPS_ALLOCATOR
#include <malloc.h>

/* The names the linker's wrap option binds. */
extern void *real_malloc(size_t size) __asm__("__real_malloc");
extern void *real_realloc(void *block, size_t size) __asm__("__real_realloc");
void *poisoned_malloc(size_t size) __asm__("__wrap_malloc");
void *poisoned_realloc(void *block, size_t size) __asm__("__wrap_realloc");

void *poisoned_malloc(size_t size) {
    void *block = real_malloc(size);
    if (block)
        Suite_Fill(block, size);
    return block;
}

void *poisoned_realloc(void *block, size_t size) {
    const size_t before = block ? malloc_usable_size(block) : 0;
    unsigned char *grown = real_realloc(block, size);
    if (grown && size > before)
        Suite_Fill(grown + before, size - before);
    return grown;
}

static void check_heap_poison(void) {
    void *(*volatile allocate)(size_t) = malloc;
    void *block = allocate(64);
    unsigned char filled[64];
    Suite_Fill(filled, sizeof filled);
    Test_Check(block && memcmp(block, filled, sizeof filled) == 0,
               "a fresh allocation holds the poison of the run");
    free(block);
}
#else
static void check_heap_poison(void) {}
#endif

/* Leaves the poison in the stack the next calls will reuse. */
[[gnu::noinline]] static void poison_stack(void) {
    volatile unsigned char scratch[48 * 1024];
    for (size_t i = 0; i < sizeof scratch; ++i)
        scratch[i] = Suite_Poison;
}

static uint64_t poisoned_run(uint64_t (*scenario)(int), int variant, unsigned char poison) {
    Suite_Poison = poison;
    check_heap_poison();
    poison_stack();
    return scenario(variant);
}

int main(void) {
    static const struct {
        const char *name;
        uint64_t (*run)(int variant);
        int variants;
    } scenarios[] = {
        {"math", Scenario_Math, MATH_VARIANTS},       {"json", Scenario_Json, JSON_VARIANTS},
        {"split", Scenario_Split, SPLIT_VARIANTS},    {"seats", Scenario_Seats, SEAT_VARIANTS},
        {"random", Scenario_Random, RANDOM_VARIANTS}, {"badges", Scenario_Badges, BADGE_VARIANTS},
        {"awards", Scenario_Awards, AWARD_VARIANTS},
    };
    enum { MOST_VARIANTS = 4 };
    for (size_t s = 0; s < sizeof scenarios / sizeof scenarios[0]; ++s) {
        uint64_t digests[MOST_VARIANTS] = {0};
        Test_Check(scenarios[s].variants <= MOST_VARIANTS, "the matrix holds every variant");
        for (int v = 0; v < scenarios[s].variants; ++v) {
            digests[v] = poisoned_run(scenarios[s].run, v, 0xA5);
            const uint64_t again = poisoned_run(scenarios[s].run, v, 0x5A);
            if (digests[v] != again) {
                (void)fprintf(stderr, "%s variant %d: %016llx under 0xA5, %016llx under 0x5A\n",
                              scenarios[s].name, v, (unsigned long long)digests[v],
                              (unsigned long long)again);
                return EXIT_FAILURE;
            }
            for (int other = 0; other < v; ++other)
                Test_Check(digests[other] != digests[v], "distinct inputs give distinct digests");
            (void)printf("%s %d %016llx\n", scenarios[s].name, v, (unsigned long long)digests[v]);
        }
    }
    return EXIT_SUCCESS;
}
