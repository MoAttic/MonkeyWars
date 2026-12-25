/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A running FNV-1a digest of observable outputs, and the check that a scenario gives the same
 * digest from two poisons. */
#ifndef FXDET_DIGEST_H
#define FXDET_DIGEST_H
#include "test_check.h"

#include <stddef.h>
#include <stdint.h>

enum { FXDET_POISON_A = 0xA5, FXDET_POISON_B = 0x5A };

typedef uint64_t (*Fxdet_Scenario)(int poison, int input);

static inline void Fxdet_Fold(uint64_t *digest, const void *bytes, size_t size) {
    const unsigned char *byte = bytes;
    for (size_t i = 0; i < size; ++i)
        *digest = (*digest ^ byte[i]) * 0x100000001B3ULL;
}

#define FXDET_FOLD(digest, value) Fxdet_Fold((digest), &(value), sizeof(value))

static inline void Fxdet_FoldInt(uint64_t *digest, int64_t value) {
    FXDET_FOLD(digest, value);
}

#define FXDET_SEED 0xCBF29CE484222325ULL

/** Runs each input from both poisons, requires equal digests, and requires every input to differ
 * from the others. */
static inline void Fxdet_Matrix(Fxdet_Scenario scenario, const int *inputs, size_t count,
                                const char *name) {
    uint64_t seen[16];
    Test_Check(count <= 16, "the matrix holds the inputs");
    for (size_t i = 0; i < count; ++i) {
        seen[i] = scenario(FXDET_POISON_A, inputs[i]);
        Test_Check(seen[i] == scenario(FXDET_POISON_B, inputs[i]), name);
        for (size_t j = 0; j < i; ++j)
            Test_Check(seen[i] != seen[j], name);
    }
}

#endif
