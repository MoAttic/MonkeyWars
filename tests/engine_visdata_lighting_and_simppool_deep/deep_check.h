/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The check counter, the fatal error trap and the pack table builder of the deep engine
 * suite.
 */
#ifndef DEEP_CHECK_H
#define DEEP_CHECK_H
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks;
static int g_failures;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        g_checks++;                                                                                \
        if (!(condition)) {                                                                        \
            g_failures++;                                                                          \
            (void)fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);             \
        }                                                                                          \
    } while (0)

static jmp_buf g_fatalJump;
static int g_fatalArmed;
static int g_fatalCount;

/* The game's fatal exit: an armed test catches it, any other call ends the run. */
_Noreturn void G_Fatal(const char *format, ...) {
    g_fatalCount++;
    if (g_fatalArmed) {
        g_fatalArmed = 0;
        longjmp(g_fatalJump, 1);
    }
    (void)fprintf(stderr, "unexpected G_Fatal: %s\n", format);
    exit(EXIT_FAILURE);
}

#define CHECK_FATAL(statement)                                                                     \
    do {                                                                                           \
        const int before_ = g_fatalCount;                                                          \
        g_fatalArmed = 1;                                                                          \
        if (setjmp(g_fatalJump) == 0) {                                                            \
            statement;                                                                             \
        }                                                                                          \
        g_fatalArmed = 0;                                                                          \
        CHECK(g_fatalCount == before_ + 1);                                                        \
    } while (0)

/**
 * Writes a pack table: the section count, one offset per section, the end offset and the zeroed
 * sections.
 * @param out Destination, large enough and word aligned.
 * @param count Number of sections.
 * @param sizes Bytes of each section, rounded up to 8.
 * @param sections Receives a pointer to each section, or NULL.
 * @return Bytes of the whole pack.
 */
static inline uint32_t Deep_Pack(void *out, uint32_t count, const uint32_t *sizes,
                                 uint8_t **sections) {
    uint32_t *words = out;
    uint32_t at = ((count + 2u) * 4u + 7u) & ~7u;
    words[0] = count;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t size = (sizes[i] + 7u) & ~7u;
        words[1 + i] = at;
        (void)memset((uint8_t *)out + at, 0, size);
        if (sections != NULL) {
            sections[i] = (uint8_t *)out + at;
        }
        at += size;
    }
    words[1 + count] = at;
    return at;
}

static inline int Deep_Report(const char *name) {
    (void)printf("%s: %d checks, %d failures\n", name, g_checks, g_failures);
    return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
#endif
