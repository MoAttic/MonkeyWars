/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Determinism harness: a scenario runs in two fresh child processes whose heap, stack and
 * scratch objects are filled with 0xA5 and with 0x5A, and the digests of the two runs must be bit
 * identical.
 */
#ifndef UI_DET_H
#define UI_DET_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "test_check.h"

/** The most digests one scenario reports. */
enum { DET_MAX = 64 };

/** The digests of one run. */
typedef struct Det {
    uint64_t value[DET_MAX];
    int count;
} Det;

/** A running FNV style digest over whole words, never over struct padding or addresses. */
typedef struct Hash {
    uint64_t state;
} Hash;

static inline Hash hash_start(void) {
    return (Hash){0xcbf29ce484222325ull};
}

static inline void hash_u64(Hash *h, uint64_t v) {
    h->state = (h->state ^ v) * 0x100000001b3ull;
    h->state ^= h->state >> 29U;
}

static inline void hash_int(Hash *h, int v) {
    hash_u64(h, (uint64_t)(uint32_t)v);
}

/** Folds the bit pattern of a float, so a difference in the last place is a different digest. */
static inline void hash_f32(Hash *h, float v) {
    uint32_t bits;
    memcpy(&bits, &v, sizeof bits);
    hash_u64(h, bits);
}

static inline void hash_bytes(Hash *h, const void *data, size_t size) {
    const unsigned char *p = data;
    size_t at = 0;
    for (; at + 8 <= size; at += 8) {
        uint64_t word;
        memcpy(&word, p + at, sizeof word);
        hash_u64(h, word);
    }
    for (; at < size; ++at)
        hash_u64(h, p[at]);
    hash_u64(h, size);
}

static inline void hash_str(Hash *h, const char *s) {
    if (!s) {
        hash_u64(h, UINT64_MAX);
        return;
    }
    hash_bytes(h, s, strlen(s));
}

/** The fill byte of this run. */
unsigned char det_fill(void);

/** Overwrites the stack below the caller with the fill byte. */
void det_dirty_stack(void);

/** Fills an object with the fill byte before the code under test writes it. */
#define DET_POISON(object) memset(&(object), det_fill(), sizeof(object))

/** Appends one digest to a run. */
static inline void det_add(Det *det, Hash h) {
    Test_Check(det->count < DET_MAX, "a run holds its digests");
    det->value[det->count++] = h.state;
}

/** One scenario: it reports its digests into out. */
typedef void (*DetScenario)(Det *out, const void *arg);

/**
 * Runs a scenario in a fresh process for each fill byte and compares the two runs.
 * @param scenario The scenario.
 * @param arg Passed to the scenario.
 * @param out Receives the digests, which both runs agreed on.
 */
void det_run_poisoned(DetScenario scenario, const void *arg, Det *out);

/** Fails unless every one of the digests differs from every other. */
void det_check_distinct(const uint64_t *value, int count, const char *what);

#endif
