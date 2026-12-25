/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shared dynamic test matrix: the display rates and the surface sizes every input, pointer, cursor, touch,
 * seat, prompt, interpolation and viewport test sweeps, so no test hardcodes a 60 Hz or 1920x1080 world.
 *
 * Each table holds the standard values and the awkward ones: 37 Hz and 984 Hz are rates no frame time divides evenly, and
 * 20000x10984, 1337x777 and 419x1999 are sizes that are neither a standard ratio nor a multiple of a tile.
 */
#ifndef TEST_MATRIX_H
#define TEST_MATRIX_H

#include <stddef.h>

/** One display rate in whole hertz. */
typedef struct TestMatrixRate {
    unsigned hz;
    const char *label;
} TestMatrixRate;

/** One surface size in pixels. */
typedef struct TestMatrixSize {
    unsigned width;
    unsigned height;
    const char *label;
} TestMatrixSize;

static const TestMatrixRate test_matrix_rates[] = {
    {24, "24 Hz"},   {30, "30 Hz"},   {37, "37 Hz"},   {50, "50 Hz"},   {60, "60 Hz"},   {75, "75 Hz"},
    {90, "90 Hz"},   {120, "120 Hz"}, {144, "144 Hz"}, {165, "165 Hz"}, {240, "240 Hz"}, {360, "360 Hz"},
    {984, "984 Hz"}, {500, "500 Hz"}, {1000, "1000 Hz"}, {2000, "2000 Hz"},
};

static const TestMatrixSize test_matrix_sizes[] = {
    {320, 240, "320x240"},       {640, 480, "640x480"},       {800, 600, "800x600"},       {1280, 720, "1280x720"},
    {1366, 768, "1366x768"},     {1920, 1080, "1920x1080"},   {2560, 1440, "2560x1440"},   {3840, 2160, "3840x2160"},
    {7680, 4320, "7680x4320"},   {20000, 10984, "20000x10984"}, {1337, 777, "1337x777"},    {419, 1999, "419x1999"},
};

#define TEST_MATRIX_RATE_COUNT (sizeof test_matrix_rates / sizeof *test_matrix_rates)
#define TEST_MATRIX_SIZE_COUNT (sizeof test_matrix_sizes / sizeof *test_matrix_sizes)

/**
 * Gives the length of one frame at a matrix rate.
 * @param rate A row of test_matrix_rates.
 * @return The frame time in seconds.
 */
static inline double TestMatrix_FrameSeconds(const TestMatrixRate *rate)
{
    return 1.0 / (double)rate->hz;
}

/**
 * Runs a callback for every rate of the matrix.
 * @param run Called once per rate with the user pointer. A nonzero result stops the sweep and is returned.
 * @param user Passed to the callback.
 * @return Zero when every call returned zero, otherwise the first nonzero result.
 */
static inline int TestMatrix_EachRate(int (*run)(const TestMatrixRate *rate, void *user), void *user)
{
    for (size_t i = 0; i < TEST_MATRIX_RATE_COUNT; ++i) {
        const int result = run(&test_matrix_rates[i], user);
        if (result)
            return result;
    }
    return 0;
}

/**
 * Runs a callback for every size of the matrix.
 * @param run Called once per size with the user pointer. A nonzero result stops the sweep and is returned.
 * @param user Passed to the callback.
 * @return Zero when every call returned zero, otherwise the first nonzero result.
 */
static inline int TestMatrix_EachSize(int (*run)(const TestMatrixSize *size, void *user), void *user)
{
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const int result = run(&test_matrix_sizes[i], user);
        if (result)
            return result;
    }
    return 0;
}

/**
 * Runs a callback for every rate and size pair of the matrix.
 * @param run Called once per pair with the user pointer. A nonzero result stops the sweep and is returned.
 * @param user Passed to the callback.
 * @return Zero when every call returned zero, otherwise the first nonzero result.
 */
static inline int TestMatrix_EachPair(int (*run)(const TestMatrixRate *rate, const TestMatrixSize *size, void *user),
                                      void *user)
{
    for (size_t i = 0; i < TEST_MATRIX_RATE_COUNT; ++i)
        for (size_t j = 0; j < TEST_MATRIX_SIZE_COUNT; ++j) {
            const int result = run(&test_matrix_rates[i], &test_matrix_sizes[j], user);
            if (result)
                return result;
        }
    return 0;
}

#endif
