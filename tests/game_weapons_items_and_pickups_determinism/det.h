/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Digests, memory poisoning and the configuration matrix. Holds no game header, so the stubs may
 * include it. */
#ifndef DET_H
#define DET_H
#include "test_check.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/** One point of the matrix: the render target and the tick rate. */
typedef struct DetConfig {
    uint32_t width, height, hz;
} DetConfig;

enum { DET_RATES = 4, DET_SIZES = 4, DET_MAX_CONFIGS = DET_RATES * DET_SIZES };

static const uint32_t k_det_rates[DET_RATES] = {37u, 60u, 144u, 984u};
static const uint32_t k_det_sizes[DET_SIZES][2] = {
    {20000u, 10984u}, {1337u, 777u}, {419u, 1999u}, {640u, 480u}};

typedef struct Det {
    uint64_t hash;
} Det;

static inline Det Det_Begin(void) {
    const Det det = {UINT64_C(1469598103934665603)};
    return det;
}

static inline void Det_Int(Det *det, int64_t value) {
    for (int i = 0; i < 8; i++) {
        det->hash ^= ((uint64_t)value >> (unsigned)(i * 8)) & 0xFFu;
        det->hash *= UINT64_C(1099511628211);
    }
}

/** Adds the bits of a float, so that two values that only print alike still differ. */
static inline void Det_Float(Det *det, float value) {
    uint32_t bits = 0;
    memcpy(&bits, &value, sizeof bits);
    Det_Int(det, (int64_t)bits);
}

/** Leaves the fill byte where the next calls put their locals, so a read of an unset local shows in
 * the digest. */
__attribute__((noinline)) static void Det_ScrubStack(uint8_t fill) {
    volatile uint8_t scratch[16384];
    for (size_t i = 0; i < sizeof scratch; i++) {
        scratch[i] = fill;
    }
}

typedef uint64_t (*DetRun)(const DetConfig *config, uint8_t fill);

/** Runs every configuration on both fills: the digests of one configuration agree, those of two
 * never do. */
static inline void Det_CheckMatrix(DetRun run, const DetConfig *configs, int count) {
    uint64_t digests[DET_MAX_CONFIGS];
    Test_Check(count > 0 && count <= DET_MAX_CONFIGS, "the matrix fits");
    for (int i = 0; i < count; i++) {
        Det_ScrubStack(0xA5);
        const uint64_t first = run(&configs[i], 0xA5);
        Det_ScrubStack(0x5A);
        const uint64_t second = run(&configs[i], 0x5A);
        Test_Check(first == second, "poisoned fresh runs give one digest");
        digests[i] = first;
        for (int j = 0; j < i; j++) {
            Test_Check(digests[j] != first, "distinct configurations give distinct digests");
        }
    }
}

/** The matrix of the tick rates alone, at one render size. */
static inline void Det_CheckRates(DetRun run) {
    DetConfig configs[DET_RATES];
    for (int i = 0; i < DET_RATES; i++) {
        configs[i] = (DetConfig){640u, 480u, k_det_rates[i]};
    }
    Det_CheckMatrix(run, configs, DET_RATES);
}

/* What the stubbed game services heard. */
typedef enum StubCall {
    STUB_SOUND,
    STUB_ACTOR_STATE,
    STUB_PLAYER_STATE,
    STUB_DEATH,
    STUB_PARTICLE,
    STUB_DRAW,
    STUB_LEVEL_BIT,
    STUB_LINKS,
    STUB_PLACE_PLAYER,
    STUB_CALL_KINDS
} StubCall;

void Stub_Reset(void);
int Stub_Count(StubCall call);
/** The last value a call of this kind carried. */
int64_t Stub_Last(StubCall call);
/** Every call so far, in order, with its values. */
uint64_t Stub_Digest(void);
void Stub_SetItem(int32_t item);
void Stub_SetAspect(float square);

#endif
