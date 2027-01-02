/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pixels of a row in chunks of 16 lanes, for the units that fill rows. The lanes are
 * the vector types of the compiler, which become SSE2, AVX2, AVX-512 or NEON registers, whatever
 * the build is for.
 */
#ifndef SOFT_LANES_H
#define SOFT_LANES_H

#include <stdint.h>
#include <string.h>

/** Part of the one loop of a row, so that each variant of that loop holds all of it. */
#define SOFT_INLINED static inline __attribute__((always_inline))

/* The processor picks the variant for its registers when the program starts. All do the same
 * arithmetic, so all give the same pixels: no product and sum is fused, which would round another
 * way where the processor can. A sanitizer build keeps the plain one, since its runtime is not up
 * yet when the pick is made. The body of a variant hands no lanes to a function by value, since the
 * two would take them in other registers. It hands over where they are. */
#pragma STDC FP_CONTRACT OFF
#if defined(__x86_64__) && !__has_feature(address_sanitizer) && !__has_feature(thread_sanitizer)
#define SOFT_VARIANTS __attribute__((target_clones("arch=x86-64-v4", "avx2", "default")))
#else
#define SOFT_VARIANTS
#endif

/** The pixels of a row that are worked on together. */
enum { CHUNK = 16 };

/** One number for each lane. A comparison sets every bit of a lane where it holds. */
typedef float Floats __attribute__((vector_size(CHUNK * 4)));
typedef int32_t Signs __attribute__((vector_size(CHUNK * 4)));
typedef uint32_t Words __attribute__((vector_size(CHUNK * 4)));

static const Floats lane_places = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
static const Signs lane_numbers = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

/** Copies lanes of four bytes. */
SOFT_INLINED void copy_lanes(void *to, const void *from, uint32_t count) {
    if (count == CHUNK)
        memcpy(to, from, CHUNK * sizeof(uint32_t)); /* a fixed size needs no call */
    else
        memcpy(to, from, count * sizeof(uint32_t));
}

#endif
