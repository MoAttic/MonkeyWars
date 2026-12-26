/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs a scenario twice from a fresh state at every odd size and tick rate and asks for the same
 * bits. Between the two runs the stack is filled with another byte and another configuration runs,
 * so a value read before it is written, or a static carried over from a run, shows as a different
 * digest. */
#ifndef GAME_DETERMINISM_H
#define GAME_DETERMINISM_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "test_check.h"
#include "../test_text.h"

typedef struct DetConfig {
    int width;
    int height;
    int hz;
} DetConfig;

typedef struct Digest {
    uint64_t hash;
    size_t bytes;
} Digest;

typedef void (*DetScenario)(const DetConfig *config, Digest *digest);

enum { DET_SIZES = 4, DET_RATES = 4, DET_CONFIGS = DET_SIZES * DET_RATES, DET_STACK = 48 * 1024 };

static inline void Digest_Bytes(Digest *digest, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i)
        digest->hash = (digest->hash ^ bytes[i]) * UINT64_C(1099511628211);
    digest->bytes += size;
}

static inline void Digest_F32(Digest *digest, float value) {
    Digest_Bytes(digest, &value, sizeof value);
}

static inline void Digest_S32(Digest *digest, int32_t value) {
    Digest_Bytes(digest, &value, sizeof value);
}

/** Seconds of one tick, in the 60 Hz frame units the game counts its time in. */
static inline float Det_FrameTime(const DetConfig *config) {
    return 60.0f / (float)config->hz;
}

[[gnu::noinline]] static void det_dirty_stack(unsigned char fill) {
    volatile unsigned char scratch[DET_STACK];
    for (size_t i = 0; i < sizeof scratch; ++i)
        scratch[i] = fill;
}

static inline Digest det_run(DetScenario scenario, const DetConfig *config, unsigned char fill) {
    Digest digest = {.hash = UINT64_C(14695981039346656037), .bytes = 0};
    det_dirty_stack(fill);
    scenario(config, &digest);
    return digest;
}

/**
 * Checks one scenario over every size and rate.
 * @param name Scenario name in the failure text.
 * @param scenario Builds its own state from nothing and hashes what it computes.
 * @param distinct The fewest different digests the sixteen configurations must give, so the digest
 * sees its inputs.
 */
static inline void Det_Check(const char *name, DetScenario scenario, int distinct) {
    static const int sizes[DET_SIZES][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    static const int rates[DET_RATES] = {1, 37, 60, 984};
    uint64_t seen[DET_CONFIGS];
    int different = 0;
    char text[160];

    for (int i = 0; i < DET_CONFIGS; ++i) {
        const DetConfig config = {sizes[i / DET_RATES][0], sizes[i / DET_RATES][1],
                                  rates[i % DET_RATES]};
        const DetConfig other = {config.height, config.width, rates[(i + 1) % DET_RATES]};
        const Digest first = det_run(scenario, &config, 0x00);
        (void)det_run(scenario, &other, 0x5A);
        const Digest second = det_run(scenario, &config, 0xA5);

        Test_Text(text, sizeof text, "%s repeats bit for bit at %dx%d and %d Hz", name,
                       config.width, config.height, config.hz);
        Test_Check(first.bytes > 0 && first.bytes == second.bytes && first.hash == second.hash,
                   text);
        bool known = false;
        for (int j = 0; j < different && !known; ++j)
            known = seen[j] == first.hash;
        if (!known)
            seen[different++] = first.hash;
    }
    Test_Text(text, sizeof text, "%s: %d distinct digests, at least %d wanted", name,
                   different, distinct);
    Test_Check(different >= distinct, text);
}
#endif
