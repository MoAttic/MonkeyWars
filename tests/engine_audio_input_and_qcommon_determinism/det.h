/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Digest support of the determinism suite. A scenario feeds every output it produces into a
 * FNV-1a digest and is run three times from fresh state, each time over output storage poisoned
 * with another byte, so an output that depends on earlier state or on uninitialised memory changes
 * the digest.
 */
#ifndef DETERMINISM_DET_H
#define DETERMINISM_DET_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_check.h"

typedef struct Det {
    uint64_t hash;
    size_t bytes;
} Det;

typedef struct DetSize {
    uint32_t width, height;
} DetSize;

static const DetSize det_sizes[] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
static const uint32_t det_rates[] = {1, 37, 60, 984};
enum { DET_SIZES = 4, DET_RATES = 4, DET_RUNS = 3 };

typedef void (*DetScenario)(Det *det, int poison, uint32_t parameter);

static inline void det_bytes(Det *det, const void *data, size_t size) {
    const unsigned char *at = data;
    for (size_t i = 0; i < size; ++i)
        det->hash = (det->hash ^ at[i]) * 0x100000001b3ULL;
    det->bytes += size;
}

/** Feeds one scalar or one padding free array. Never a struct with padding. */
#define DET(det, value) det_bytes((det), &(value), sizeof(value))

static inline void det_u64(Det *det, uint64_t value) {
    det_bytes(det, &value, sizeof value);
}

/** A fixed input stream, so every run of a scenario is fed alike. */
static inline uint32_t det_next(uint32_t *state) {
    *state = *state * 1664525u + 1013904223u;
    return *state >> 8u;
}

/** A value from -1 to just under 1. */
static inline float det_unit(uint32_t *state) {
    return (float)(det_next(state) & 0xFFFFu) / 32768.0f - 1.0f;
}

/**
 * Runs a scenario DET_RUNS times and requires one digest.
 * @return The digest.
 */
static inline uint64_t det_repeat(const char *name, DetScenario scenario, uint32_t parameter) {
    static const int poison[DET_RUNS] = {0x00, 0xA5, 0xFF};
    Det first = {0};
    for (int run = 0; run < DET_RUNS; ++run) {
        Det det = {.hash = 0xcbf29ce484222325ULL};
        scenario(&det, poison[run], parameter);
        Test_Check(det.bytes > 0, name);
        if (run == 0) {
            first = det;
        } else if (det.hash != first.hash || det.bytes != first.bytes) {
            (void)fprintf(
                stderr,
                "FAIL: %s(%u) run %d digest %016llx of %zu bytes, first run %016llx of %zu bytes\n",
                name, parameter, run, (unsigned long long)det.hash, det.bytes,
                (unsigned long long)first.hash, first.bytes);
            exit(EXIT_FAILURE);
        }
    }
    return first.hash;
}

/** Runs a scenario over every parameter and requires the parameters to change the digest, so it is
 * never vacuous. */
static inline void det_sweep(const char *name, DetScenario scenario, size_t count) {
    uint64_t seen[8] = {0};
    for (size_t i = 0; i < count && i < 8; ++i) {
        seen[i] = det_repeat(name, scenario, (uint32_t)i);
        for (size_t j = 0; j < i; ++j)
            Test_Check(seen[i] != seen[j], name);
    }
}

#endif
