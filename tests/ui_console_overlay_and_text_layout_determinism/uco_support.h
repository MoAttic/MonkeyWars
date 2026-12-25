/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared helpers of the console, overlay and text layout suite: a running digest, poisoned fresh
 * processes and the odd surface sizes and tick rates every determinism run sweeps. */
#ifndef UCO_SUPPORT_H
#define UCO_SUPPORT_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "test_check.h"

typedef struct UcoSize {
    uint32_t width, height;
} UcoSize;

static const UcoSize uco_sizes[] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
static const unsigned uco_rates[] = {37, 60, 144, 984};

enum {
    UCO_SIZE_COUNT = sizeof uco_sizes / sizeof *uco_sizes,
    UCO_RATE_COUNT = sizeof uco_rates / sizeof *uco_rates
};

/* The start value of an FNV-1a digest. */
static const uint64_t uco_digest_seed = 1469598103934665603ull;

static inline void uco_hash(uint64_t *digest, const void *bytes, size_t size) {
    const unsigned char *p = bytes;
    for (size_t i = 0; i < size; ++i)
        *digest = (*digest ^ p[i]) * 1099511628211ull;
}

/* Words are hashed by value, never by reading their storage as bytes. */
static inline void uco_hash_u32(uint64_t *digest, uint32_t value) {
    for (unsigned shift = 0; shift < 32u; shift += 8u)
        *digest = (*digest ^ ((value >> shift) & 255u)) * 1099511628211ull;
}

static inline void uco_hash_words(uint64_t *digest, const uint32_t *words, size_t count) {
    for (size_t i = 0; i < count; ++i)
        uco_hash_u32(digest, words[i]);
}

/* Floats are hashed by their bits, so a digest only matches when every value is bit identical. */
static inline void uco_hash_floats(uint64_t *digest, const float *values, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        uint32_t bits;
        memcpy(&bits, &values[i], sizeof bits);
        uco_hash_u32(digest, bits);
    }
}

/**
 * Runs a scenario in a fresh forked process whose new heap memory and dead stack are filled with a
 * byte, and returns the digest the scenario answers. The child exits through exit(), so a sanitizer
 * report or a leak fails the test.
 * @param fill The poison byte.
 * @param scenario Builds everything it needs, draws, tears down and answers its digest.
 */
uint64_t uco_poisoned_run(unsigned char fill, uint64_t (*scenario)(void));

#endif
