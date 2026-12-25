/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Shared helpers of the headless input end to end suites: a check that names the matrix row it failed on, and a
 * tolerance compare. Every expected value in the suites is computed from the inputs by a formula, never read from a table.
 */
#ifndef E2E_CHECK_H
#define E2E_CHECK_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** Stops the test with the source line and a formatted message when a condition does not hold. */
#define E2E_CHECK(condition, ...)                                                                  \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);                             \
            (void)fprintf(stderr, __VA_ARGS__);                                                    \
            (void)fputc('\n', stderr);                                                             \
            exit(EXIT_FAILURE);                                                                    \
        }                                                                                          \
    } while (0)

/**
 * Compares two numbers with an absolute tolerance.
 * @param a First number.
 * @param b Second number.
 * @param tolerance Largest allowed difference.
 * @return True when both are finite and differ by no more than the tolerance.
 */
static inline bool E2E_Near(double a, double b, double tolerance)
{
    return isfinite(a) && isfinite(b) && fabs(a - b) <= tolerance;
}

/**
 * Tells whether two objects hold the same bytes: the proof that a refused call wrote nothing.
 * @param a First object.
 * @param b Second object.
 * @param size Size of each in bytes.
 * @return True when every byte matches.
 */
static inline bool E2E_SameBytes(const void *a, const void *b, size_t size)
{
    return memcmp(a, b, size) == 0;
}

#endif
