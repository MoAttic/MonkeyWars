/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shared pieces of the determinism suite: a running digest, the poison of a run and the
 * scenarios. A scenario takes a variant of its inputs and returns the digest of everything the
 * units answered. */
#ifndef QCOMMON_DETERMINISM_SUITE_H
#define QCOMMON_DETERMINISM_SUITE_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "test_check.h"

typedef struct {
    uint64_t value;
} Digest;

static inline Digest Digest_Start(void) {
    return (Digest){UINT64_C(0xCBF29CE484222325)};
}

static inline void Digest_Bytes(Digest *digest, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i)
        digest->value = (digest->value ^ at[i]) * UINT64_C(0x100000001B3);
}

static inline void Digest_U64(Digest *digest, uint64_t value) {
    Digest_Bytes(digest, &value, sizeof value);
}

static inline void Digest_Int(Digest *digest, int value) {
    Digest_U64(digest, (uint64_t)value);
}

static inline void Digest_Float(Digest *digest, float value) {
    Digest_Bytes(digest, &value, sizeof value);
}

/* The byte that fills fresh memory in this run. */
extern unsigned char Suite_Poison;

static inline void Suite_Fill(void *object, size_t size) {
    memset(object, Suite_Poison, size);
}

/* True when a call left every byte of an output as the run filled it. */
static inline bool Suite_Untouched(const void *object, size_t size) {
    const unsigned char *at = object;
    for (size_t i = 0; i < size; ++i)
        if (at[i] != Suite_Poison)
            return false;
    return true;
}

enum { MATH_VARIANTS = 4, JSON_VARIANTS = 4, SPLIT_VARIANTS = 4, SEAT_VARIANTS = 4 };
enum { RANDOM_VARIANTS = 4, BADGE_VARIANTS = 4, AWARD_VARIANTS = 4 };

uint64_t Scenario_Math(int variant);
uint64_t Scenario_Json(int variant);
uint64_t Scenario_Split(int variant);
uint64_t Scenario_Seats(int variant);
uint64_t Scenario_Random(int variant);
uint64_t Scenario_Badges(int variant);
uint64_t Scenario_Awards(int variant);

#endif
