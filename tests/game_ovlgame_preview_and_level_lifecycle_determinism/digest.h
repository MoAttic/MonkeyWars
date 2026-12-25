/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The digest and the poisoned run matrix the three lifecycle suites share. A digest takes named
 * fields only: never padding and never an address, so two runs over different memory fills can be
 * compared bit for bit. */
#ifndef LIFECYCLE_DIGEST_H
#define LIFECYCLE_DIGEST_H

#include "test_check.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { RESOLUTIONS = 4, RATES = 4, CASES = RESOLUTIONS * RATES, POISON_A = 0xA5, POISON_B = 0x5A };

typedef struct Case {
    int width, height, rate, index;
} Case;

typedef uint64_t (*CaseRun)(const Case *input, unsigned char fill);

typedef struct Digest {
    uint64_t value;
} Digest;

static inline Digest digest_start(void) {
    return (Digest){UINT64_C(14695981039346656037)};
}

static inline void digest_bytes(Digest *digest, const void *bytes, size_t size) {
    const unsigned char *at = bytes;

    for (size_t i = 0; i < size; i++) {
        digest->value = (digest->value ^ at[i]) * UINT64_C(1099511628211);
    }
}

static inline void digest_int(Digest *digest, int64_t value) {
    digest_bytes(digest, &value, sizeof value);
}

/* A float goes in by its bits, so a sign of zero or a last place that moved is seen. */
static inline void digest_float(Digest *digest, float value) {
    digest_bytes(digest, &value, sizeof value);
}

/* Runs every case over both fills: the fills agree, a second run repeats the first, and no two
 * cases agree. */
static inline void digest_matrix(CaseRun run, const char *name) {
    static const int sizes[RESOLUTIONS][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    static const int rates[RATES] = {37, 60, 144, 984};
    uint64_t seen[CASES];

    for (int i = 0; i < CASES; i++) {
        const Case input = {sizes[i / RATES][0], sizes[i / RATES][1], rates[i % RATES], i};

        seen[i] = run(&input, POISON_A);
        Test_Check(run(&input, POISON_B) == seen[i],
                   "a run does not depend on what its memory held before");
        Test_Check(run(&input, POISON_A) == seen[i], "a run repeats itself after other runs");
        for (int j = 0; j < i; j++) {
            Test_Check(seen[j] != seen[i], "another resolution or tick rate gives another digest");
        }
    }
    printf("%s: ok\n", name);
}

#endif
