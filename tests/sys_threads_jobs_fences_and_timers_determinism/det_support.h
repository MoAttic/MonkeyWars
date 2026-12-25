/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef DET_SUPPORT_H
#define DET_SUPPORT_H
/* The digest and the memory poison the determinism suite shares. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "test_check.h"

enum { DET_POISON_A = 0xA5, DET_POISON_B = 0x5A };

#define DET_DIGEST_SEED UINT64_C(1469598103934665603)

/* FNV-1a over a byte range, continued from digest. */
static inline uint64_t det_digest(uint64_t digest, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i)
        digest = (digest ^ at[i]) * UINT64_C(1099511628211);
    return digest;
}

static inline uint64_t det_digest_u64(uint64_t digest, uint64_t value) {
    return det_digest(digest, &value, sizeof value);
}

/* A heap block holding nothing but the poison byte, so a value read before it is written differs
 * between two runs. */
static inline void *det_poisoned(size_t size, int fill) {
    void *block = malloc(size);
    Test_Check(block != NULL, "a poisoned block is allocated");
    memset(block, fill, size);
    return block;
}

/* Leaves freed blocks of many sizes full of the poison byte for the allocator to hand out again. */
static inline void det_scribble_heap(int fill) {
    enum { BLOCKS = 64 };
    void *blocks[BLOCKS];
    for (size_t i = 0; i < BLOCKS; ++i)
        blocks[i] = det_poisoned((i + 1) * 64, fill);
    for (size_t i = 0; i < BLOCKS; ++i)
        free(blocks[i]);
}

#endif
