/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The check counter and the fixed seed generator the deep tests share. */
#ifndef DEEP_CHECK_H
#define DEEP_CHECK_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int deep_failures;

static inline void deep_check(int ok, const char *what, const char *file, int line) {
    if (ok)
        return;
    (void)fprintf(stderr, "%s:%d: %s\n", file, line, what);
    deep_failures++;
}
#define EXPECT(x) deep_check((x) ? 1 : 0, #x, __FILE__, __LINE__)

/* xorshift32 from a fixed seed, so every run mutates the same bytes. */
static inline uint32_t deep_next(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    return *state = x;
}

/* An exact size heap copy: a read past it is a sanitizer report. */
static inline void *deep_copy(const void *data, size_t size) {
    void *copy = malloc(size ? size : 1u);
    if (!copy)
        exit(2);
    if (size)
        memcpy(copy, data, size);
    return copy;
}
#endif
