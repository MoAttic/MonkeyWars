/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PACKAGING_DETERMINISM_H
#define PACKAGING_DETERMINISM_H
/* Every producer runs once over each poison byte. Output that reads memory nothing wrote differs
 * between the runs. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif

#include "test_check.h"

enum { RUNS = 2 };
static const uint8_t poisons[RUNS] = {0xA5, 0x3C};

/* Poisons what the next allocations hand out: freed blocks of many sizes hold the byte, and glibc
 * also fills every fresh block with a value made from it. The sanitizer build fills fresh blocks with
 * one value in both runs, so there the poisoned stack and struct bytes are what can differ. */
static inline void poison_heap(uint8_t byte) {
#ifdef __GLIBC__
    (void)mallopt(M_PERTURB, byte);
#endif
    enum { SIZES = 14, EACH = 4 };
    void *blocks[SIZES][EACH];
    for (size_t i = 0; i < SIZES; ++i)
        for (size_t k = 0; k < EACH; ++k) {
            const size_t size = (size_t)24 << i;
            blocks[i][k] = malloc(size);
            Test_Check(blocks[i][k] != nullptr, "poison block");
            memset(blocks[i][k], byte, size);
        }
    for (size_t i = 0; i < SIZES; ++i)
        for (size_t k = 0; k < EACH; ++k)
            free(blocks[i][k]);
}

static inline void same_bytes(const void *a, size_t an, const void *b, size_t bn,
                              const char *what) {
    Test_Check(an == bn && !memcmp(a, b, an), what);
}

#endif
