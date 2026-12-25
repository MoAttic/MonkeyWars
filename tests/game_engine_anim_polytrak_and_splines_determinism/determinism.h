/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared parts of the determinism tests: the digest, the memory poison and the matrix of poisoned
 * runs across tick rates. A scenario must overwrite every record it reads, so a digest that follows
 * the poison names a read of memory the engine never wrote. */
#ifndef ANIM_DETERMINISM_H
#define ANIM_DETERMINISM_H

#include "test_check.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { TICK_RATES = 4, POISON_FIRST = 0xA5, POISON_SECOND = 0x5A, STACK_POISON_BYTES = 16384 };

static const int k_tickRates[TICK_RATES] = {37, 60, 144, 984};

typedef struct {
    uint64_t hash;
} Digest;

static inline void Digest_Start(Digest *digest) {
    digest->hash = 0xcbf29ce484222325u;
}

static inline void Digest_Bytes(Digest *digest, const void *data, size_t size) {
    const unsigned char *bytes = data;

    for (size_t i = 0; i < size; i++) {
        digest->hash = (digest->hash ^ bytes[i]) * 0x100000001b3u;
    }
}

#define DIGEST_VALUE(digest, value) Digest_Bytes((digest), &(value), sizeof(value))

static inline void Digest_Int(Digest *digest, int64_t value) {
    DIGEST_VALUE(digest, value);
}

/* Leaves the poison in the stack frames the next calls will use. */
__attribute__((noinline)) static void Poison_Stack(int poison) {
    volatile unsigned char frame[STACK_POISON_BYTES];

    for (size_t i = 0; i < sizeof frame; i++) {
        frame[i] = (unsigned char)poison;
    }
}

typedef uint64_t (*Scenario)(int input, int hz, int poison);

/* Each input runs at every tick rate over both poisons. Equal runs agree, and no two inputs or
 * rates agree. */
static inline void Determinism_Check(Scenario scenario, int inputs, const char *name) {
    enum { MAX_INPUTS = 8 };
    uint64_t seen[MAX_INPUTS * TICK_RATES];
    int count = 0;

    Test_Check(inputs <= MAX_INPUTS, "the matrix holds every input");
    for (int input = 0; input < inputs; input++) {
        for (int rate = 0; rate < TICK_RATES; rate++) {
            Poison_Stack(POISON_FIRST);
            const uint64_t first = scenario(input, k_tickRates[rate], POISON_FIRST);
            Poison_Stack(POISON_SECOND);
            const uint64_t second = scenario(input, k_tickRates[rate], POISON_SECOND);

            if (first != second) {
                (void)fprintf(stderr, "%s: input %d at %d Hz follows the poison\n", name, input,
                              k_tickRates[rate]);
                Test_Check(false, "poisoned runs give one digest");
            }
            for (int i = 0; i < count; i++) {
                if (seen[i] == first) {
                    (void)fprintf(stderr, "%s: input %d at %d Hz repeats run %d\n", name, input,
                                  k_tickRates[rate], i);
                    Test_Check(false, "distinct runs give distinct digests");
                }
            }
            seen[count++] = first;
        }
    }
}

#endif
