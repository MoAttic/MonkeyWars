/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file det.h
 * @brief The determinism matrix of the frontend tests. A scenario runs in a process of its own
 * whose stack and heap are filled with 0xA5 or 0x5A, at odd window sizes and tick rates, and
 * reports one digest of what it left behind. The two fills must give the same digest. A change of
 * an input must change it where the scenario reads that input, and must leave it alone where the
 * scenario does not. Each run is a CTest entry:
 *   run <seed> <point> <fill 0|1> <folder>   writes the digest of one run
 *   check <folder>                           compares every run of the matrix
 */
#ifndef FRONTEND_DET_H
#define FRONTEND_DET_H

#include <malloc.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../test_fresh.h"
#include "../test_text.h"
#include "test_check.h"

/** The inputs of one run. */
typedef struct DetInput {
    int width;
    int height;
    int hz;
    int seed; /* picks the choices the scenario makes */
    int fill; /* the byte that poisons memory, which no digest may depend on */
} DetInput;

/** A running FNV-1a digest. */
typedef struct Det {
    uint64_t value;
} Det;

/** A scenario: it plays with the inputs and adds what it left behind to the digest. */
typedef void (*DetScenario)(const DetInput *input, Det *det);

/** Which inputs a scenario reads, so which change its digest. The seed always does. */
typedef struct DetReads {
    bool size;
    bool rate;
} DetReads;

enum { DET_SIZES = 4, DET_POINTS = 7, DET_SEEDS = 2, DET_STACK_BYTES = 65536 };

static inline void det_bytes(Det *det, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; i++) {
        det->value = (det->value ^ at[i]) * 0x100000001B3ULL;
    }
}

static inline void det_int(Det *det, int64_t value) {
    det_bytes(det, &value, sizeof value);
}

/** Adds a text up to its end mark, and the end mark, so neighbouring texts do not run together. */
static inline void det_text(Det *det, const char *text) {
    det_bytes(det, text ? text : "?", text ? strlen(text) + 1 : 2);
}

/** Leaves the fill byte in the stack the next calls will use. */
[[gnu::noinline]] static void det_poison_stack(int fill) {
    volatile unsigned char stack[DET_STACK_BYTES];
    for (size_t i = 0; i < sizeof stack; i++) {
        stack[i] = (unsigned char)fill;
    }
}

/** The number one word of the command line names, below the limit. */
static int det_number(const char *word, int limit) {
    char *end = nullptr;
    const long number = strtol(word, &end, 10);
    Test_Check(end != word && *end == '\0' && number >= 0 && number < limit, "a run of the matrix");
    return (int)number;
}

static void det_path(char *path, size_t size, const char *folder, int seed, int at, int fill) {
    Test_Text(path, size, "%s/%d.%d.%d", folder, seed, at, fill);
}

/** Checks that two digests differ exactly when the scenario reads what was changed between them. */
static void det_compare(uint64_t first, uint64_t second, bool read_by_scenario, const char *what) {
    Test_Check((first != second) == read_by_scenario, what);
}

/**
 * Plays one run of the matrix, or checks the digests of all of them. The matrix runs the scenario
 * over the window sizes at 60 Hz and the tick rates at 640x480, with every seed and both fills.
 * @param argc The command line of the program.
 * @param argv The command line of the program.
 * @param name Printed with a failing run.
 * @param scenario The scenario.
 * @param reads Which inputs the scenario reads.
 */
static void det_matrix(int argc, char **argv, const char *name, DetScenario scenario,
                       DetReads reads) {
    /* The first DET_SIZES points differ in size alone, the last DET_RATES in tick rate alone. */
    static const int points[DET_POINTS][3] = {{20000, 10984, 60}, {1337, 777, 60}, {419, 1999, 60},
                                              {640, 480, 60},     {640, 480, 37},  {640, 480, 144},
                                              {640, 480, 984}};
    static const int fills[2] = {0xA5, 0x5A};
    char path[4096];
    if (argc == 6 && strcmp(argv[1], "run") == 0) {
        const int seed = det_number(argv[2], DET_SEEDS);
        const int at = det_number(argv[3], DET_POINTS);
        const int fill = det_number(argv[4], 2);
        const DetInput input = {points[at][0], points[at][1], points[at][2], seed, fills[fill]};
        (void)mallopt(M_PERTURB, input.fill);
        det_poison_stack(input.fill);
        Det det = {.value = 0xCBF29CE484222325ULL};
        scenario(&input, &det);
        det_path(path, sizeof path, argv[5], seed, at, fill);
        Test_FreshWrite(path, &det.value, sizeof det.value);
        Test_Flush(nullptr);
        _exit(EXIT_SUCCESS);
    }
    Test_Check(argc == 3 && strcmp(argv[1], "check") == 0, "name a run or check");
    static uint64_t digest[DET_SEEDS][DET_POINTS];
    for (int seed = 0; seed < DET_SEEDS; seed++) {
        for (int at = 0; at < DET_POINTS; at++) {
            uint64_t other = 0;
            det_path(path, sizeof path, argv[2], seed, at, 0);
            Test_FreshRead(path, &digest[seed][at], sizeof digest[seed][at]);
            det_path(path, sizeof path, argv[2], seed, at, 1);
            Test_FreshRead(path, &other, sizeof other);
            if (other != digest[seed][at]) {
                (void)fprintf(stderr, "%s: %dx%d at %d Hz, seed %d\n", name, points[at][0],
                              points[at][1], points[at][2], seed);
                Test_Check(false, "both memory fills give one digest");
            }
        }
    }
    for (int at = 0; at < DET_POINTS; at++) {
        det_compare(digest[0][at], digest[1][at], true, "other choices give another digest");
    }
    for (int seed = 0; seed < DET_SEEDS; seed++) {
        for (int at = 0; at < DET_SIZES; at++) {
            for (int other = at + 1; other < DET_SIZES; other++) {
                det_compare(digest[seed][at], digest[seed][other], reads.size,
                            "the window size changes the digest only where it is read");
            }
        }
        /* 640x480 at 60 Hz is the last of the sizes and the first of the rates. */
        for (int at = DET_SIZES - 1; at < DET_POINTS; at++) {
            for (int other = at + 1; other < DET_POINTS; other++) {
                det_compare(digest[seed][at], digest[seed][other], reads.rate,
                            "the tick rate changes the digest only where it is read");
            }
        }
    }
}

#endif
