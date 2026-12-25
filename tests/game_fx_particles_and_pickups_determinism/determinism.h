/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs a scenario on memory filled with different poison bytes and compares the digests of
 * everything it produced, for every odd screen size and tick rate. A scenario that depends on what
 * a record held before its initialiser, or on what an earlier run left on the stack, gives a digest
 * that differs. */
#ifndef DETERMINISM_H
#define DETERMINISM_H
#include "test_check.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct DetRun {
    unsigned width, height, hz;
    int poison;
} DetRun;

typedef struct Digest {
    uint64_t hash;
} Digest;

typedef void DetScenario(const DetRun *run, Digest *digest);

enum { DET_SIZES = 4, DET_RATES = 4, DET_STACK = 65536 };

/** Folds bytes into a digest: FNV-1a taken eight bytes at a time, so whole records stay cheap. */
static inline void Det_Bytes(Digest *digest, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; i += sizeof(uint64_t)) {
        uint64_t word = 0;
        memcpy(&word, bytes + i, size - i < sizeof word ? size - i : sizeof word);
        digest->hash = (digest->hash ^ word) * UINT64_C(0x100000001B3);
    }
}

#define DET_ADD(digest, value) Det_Bytes((digest), &(value), sizeof(value))

/** Folds a number that has no storage of its own, such as an index or a truth value. */
static inline void Det_Int(Digest *digest, long long value) {
    DET_ADD(digest, value);
}

/** The frame step of a tick rate, in the game's sixtieths of a second. */
static inline float Det_Step(const DetRun *run) {
    return 60.0f / (float)run->hz;
}

/** Fills the stack a scenario is about to use, so a value it never wrote is not the last run's. */
__attribute__((noinline)) static void Det_PoisonStack(int poison) {
    volatile unsigned char stack[DET_STACK];
    for (size_t i = 0; i < sizeof stack; ++i) {
        stack[i] = (unsigned char)poison;
    }
}

static inline uint64_t Det_Once(DetScenario *scenario, DetRun run) {
    Digest digest = {UINT64_C(0xCBF29CE484222325)};
    Det_PoisonStack(run.poison);
    scenario(&run, &digest);
    return digest.hash;
}

/** Checks that every size and rate gives one digest whatever the poison, and that the inputs do
 * reach the digest. */
static inline void Det_Check(const char *name, DetScenario *scenario) {
    static const unsigned sizes[DET_SIZES][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    static const unsigned rates[DET_RATES] = {1, 37, 60, 984};
    static const int poisons[] = {0x00, 0xA5, 0xFF, 0x00};
    uint64_t first = 0;
    int differing = 0;

    for (int size = 0; size < DET_SIZES; ++size) {
        for (int rate = 0; rate < DET_RATES; ++rate) {
            DetRun run = {sizes[size][0], sizes[size][1], rates[rate], poisons[0]};
            const uint64_t expected = Det_Once(scenario, run);
            for (size_t p = 1; p < sizeof poisons / sizeof poisons[0]; ++p) {
                run.poison = poisons[p];
                if (Det_Once(scenario, run) != expected) {
                    (void)fprintf(stderr, "%s: %ux%u at %u Hz, poison 0x%02X\n", name, run.width,
                                  run.height, run.hz, (unsigned)run.poison);
                    Test_Check(false, "repeated runs give one digest");
                }
            }
            if (size == 0 && rate == 0) {
                first = expected;
            }
            differing += expected != first;
        }
    }
    Test_Check(differing > 0, "the digest follows the size or the rate");
}
#endif
