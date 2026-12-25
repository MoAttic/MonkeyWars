/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shared test matrix holds the rates and sizes the subsystem tests sweep: the standard ones and the awkward ones. */
#include "test_check.h"
#include "test_matrix.h"

/**
 * Counts one pair and refuses a zero rate or size.
 *
 * @param rate Matrix rate.
 * @param size Matrix size.
 * @param user Pointer to the pair counter.
 * @return Zero when the pair is usable.
 */
static int count_pair(const TestMatrixRate *rate, const TestMatrixSize *size, void *user) {
    if (!rate->hz || !size->width || !size->height || TestMatrix_FrameSeconds(rate) <= 0.0)
        return 1;
    ++*(size_t *)user;
    return 0;
}

/**
 * Checks that a rate is in the matrix.
 *
 * @param hz The rate in hertz.
 * @return True when the matrix holds it.
 */
static bool has_rate(unsigned hz) {
    for (size_t i = 0; i < TEST_MATRIX_RATE_COUNT; ++i)
        if (test_matrix_rates[i].hz == hz)
            return true;
    return false;
}

/**
 * Checks that a size is in the matrix.
 *
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @return True when the matrix holds it.
 */
static bool has_size(unsigned width, unsigned height) {
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i)
        if (test_matrix_sizes[i].width == width && test_matrix_sizes[i].height == height)
            return true;
    return false;
}

/**
 * Counts one pair and stops the sweep at the third.
 *
 * @param rate Matrix rate.
 * @param size Matrix size.
 * @param user Pointer to the pair counter.
 * @return Seven at the third pair, else zero.
 */
static int stop_at_third(const TestMatrixRate *rate, const TestMatrixSize *size, void *user) {
    (void)rate;
    (void)size;
    return ++*(size_t *)user == 3 ? 7 : 0;
}

/**
 * Runs the matrix checks.
 *
 * @return Zero when every check held.
 */
int main(void) {
    size_t visited = 0;
    Test_Check(TestMatrix_EachPair(stop_at_third, &visited) == 7 && visited == 3, "a failing pair stops the sweep");
    Test_Check(has_rate(60) && has_rate(144) && has_rate(240) && has_rate(500) && has_rate(1000) && has_rate(2000),
               "the display rates up to 2000 Hz");
    Test_Check(has_rate(37) && has_rate(984), "the awkward rates");
    Test_Check(has_size(1920, 1080) && has_size(640, 480) && has_size(20000, 10984) && has_size(1337, 777) &&
                   has_size(419, 1999),
               "the standard and the awkward sizes");
    size_t pairs = 0;
    Test_Check(TestMatrix_EachPair(count_pair, &pairs) == 0, "every pair is usable");
    Test_Check(pairs == TEST_MATRIX_RATE_COUNT * TEST_MATRIX_SIZE_COUNT, "every pair is visited once");
    return 0;
}
