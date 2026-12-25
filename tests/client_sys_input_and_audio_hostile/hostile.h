/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The check macro, the repeatable byte source and the exact size copy the hostile input
 * tests share. */
#ifndef HOSTILE_H
#define HOSTILE_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);             \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

/** A small fixed generator, so every run feeds the same bytes. */
static inline uint32_t hostile_next(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return x;
}

/** A heap copy of exactly size bytes, so the sanitizer sees any read past the end. The caller frees
 * it. */
static inline void *hostile_exact(const void *data, size_t size) {
    void *copy = malloc(size ? size : 1);
    CHECK(copy != nullptr);
    if (size)
        memcpy(copy, data, size);
    return copy;
}

#endif
