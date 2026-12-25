/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bit digests of a scenario over odd world sizes and tick rates. Every run starts from reset state
 * with the dead stack filled with a pattern. A second pass walks the cases backwards with another
 * pattern, so a result that depends on an uninitialized local or on state left by another case
 * changes its digest. */
#ifndef PHYSICS_DIGEST_H
#define PHYSICS_DIGEST_H
#include "test_check.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    uint64_t hash;
} Digest;

typedef struct {
    float width;
    float depth;
    int hz;
} Case;

typedef void (*Scenario)(Digest *digest, const Case *at);

static inline void digest_bytes(Digest *digest, const void *data, size_t size) {
    const unsigned char *bytes = data;

    for (size_t i = 0; i < size; i++) {
        digest->hash = (digest->hash ^ bytes[i]) * UINT64_C(1099511628211);
    }
}

static inline void digest_int(Digest *digest, int value) {
    digest_bytes(digest, &value, sizeof value);
}

/* A result that is not finite would compare equal to itself and hide a broken step. */
static inline void digest_float(Digest *digest, float value) {
    Test_Check(isfinite(value), "every digested value is finite");
    digest_bytes(digest, &value, sizeof value);
}

static inline void digest_floats(Digest *digest, const void *values, size_t count) {
    for (size_t i = 0; i < count; i++) {
        float value;

        memcpy(&value, (const unsigned char *)values + i * sizeof value, sizeof value);
        digest_float(digest, value);
    }
}

/* The frame time of the game counts 60 Hz frames. */
static inline float frame_step(const Case *at) {
    return 60.0f / (float)at->hz;
}

__attribute__((noinline)) static void poison_stack(unsigned char pattern) {
    volatile unsigned char dead[24576];

    for (size_t i = 0; i < sizeof dead; i++) {
        dead[i] = pattern;
    }
}

static uint64_t run_case(Scenario scenario, const Case *at, unsigned char pattern) {
    Digest digest = {UINT64_C(14695981039346656037)};

    poison_stack(pattern);
    scenario(&digest, at);
    return digest.hash;
}

/* distinct is the fewest different digests the sixteen cases must give, so a scenario that ignores
 * its inputs fails. */
static void check_scenario(const char *name, Scenario scenario, int distinct) {
    static const float sizes[][2] = {
        {1.0f, 1.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}, {20000.0f, 10984.0f}};
    static const int rates[] = {1, 37, 60, 984};
    uint64_t first[16];
    Case cases[16];
    int different = 0;

    for (int i = 0; i < 16; i++) {
        cases[i] = (Case){sizes[i / 4][0], sizes[i / 4][1], rates[i % 4]};
        first[i] = run_case(scenario, &cases[i], 0x00);
    }
    for (int i = 15; i >= 0; i--) {
        if (run_case(scenario, &cases[i], 0xA5) != first[i]) {
            (void)fprintf(stderr, "%s: %gx%g at %d Hz differs between runs\n", name,
                          (double)cases[i].width, (double)cases[i].depth, cases[i].hz);
            exit(EXIT_FAILURE);
        }
    }
    for (int i = 0; i < 16; i++) {
        int seen = 0;

        for (int j = 0; j < i; j++) {
            seen += first[j] == first[i];
        }
        different += !seen;
    }
    if (different < distinct) {
        (void)fprintf(stderr, "%s: %d distinct digests, expected at least %d\n", name, different,
                      distinct);
        exit(EXIT_FAILURE);
    }
    printf("%s: ok, %d distinct digests\n", name, different);
}
#endif
