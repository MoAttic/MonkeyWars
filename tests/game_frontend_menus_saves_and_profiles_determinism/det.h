/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file det.h
 * @brief The determinism matrix of the frontend tests. A scenario runs in a fresh child process
 * whose stack and heap are filled with 0xA5 or 0x5A, at odd window sizes and tick rates, and
 * reports one digest of what it left behind. The two fills must give the same digest. A change of
 * an input must change it where the scenario reads that input, and must leave it alone where the
 * scenario does not.
 */
#ifndef FRONTEND_DET_H
#define FRONTEND_DET_H

#include <malloc.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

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

/** A run under way. */
typedef struct DetChild {
    pid_t pid;
    int end; /* the pipe its digest comes through */
} DetChild;

/**
 * Starts a scenario in a fresh child of this process.
 * @param scenario The scenario.
 * @param input Its inputs.
 * @return The child.
 */
static DetChild det_start(DetScenario scenario, const DetInput *input) {
    int ends[2];
    Test_Check(pipe(ends) == 0, "a pipe opens");
    Test_Flush(nullptr);
    const pid_t child = fork();
    Test_Check(child >= 0, "a child starts");
    if (child == 0) {
        (void)close(ends[0]);
        (void)mallopt(M_PERTURB, input->fill);
        det_poison_stack(input->fill);
        Det det = {.value = 0xCBF29CE484222325ULL};
        scenario(input, &det);
        const bool sent = write(ends[1], &det.value, sizeof det.value) == (ssize_t)sizeof det.value;
        Test_Flush(nullptr);
        _exit(sent ? 0 : 1);
    }
    (void)close(ends[1]);
    return (DetChild){child, ends[0]};
}

/**
 * Waits for a run.
 * @param child The child.
 * @return Its digest.
 */
static uint64_t det_finish(DetChild child) {
    uint64_t digest = 0;
    const ssize_t got = read(child.end, &digest, sizeof digest);
    (void)close(child.end);
    int status = 0;
    Test_Check(waitpid(child.pid, &status, 0) == child.pid && WIFEXITED(status) &&
                   WEXITSTATUS(status) == 0,
               "the child run passes");
    Test_Check(got == (ssize_t)sizeof digest, "the child reports its digest");
    return digest;
}

/** Checks that two digests differ exactly when the scenario reads what was changed between them. */
static void det_compare(uint64_t first, uint64_t second, bool read_by_scenario, const char *what) {
    Test_Check((first != second) == read_by_scenario, what);
}

/**
 * Runs a scenario over the window sizes at 60 Hz and the tick rates at 640x480, with every seed and
 * both fills, all runs side by side, and checks the digests.
 * @param name Printed with a failing run.
 * @param scenario The scenario.
 * @param reads Which inputs the scenario reads.
 */
static void det_matrix(const char *name, DetScenario scenario, DetReads reads) {
    /* The first DET_SIZES points differ in size alone, the last DET_RATES in tick rate alone. */
    static const int points[DET_POINTS][3] = {{20000, 10984, 60}, {1337, 777, 60}, {419, 1999, 60},
                                              {640, 480, 60},     {640, 480, 37},  {640, 480, 144},
                                              {640, 480, 984}};
    static uint64_t digest[DET_SEEDS][DET_POINTS];
    static DetChild children[DET_SEEDS][DET_POINTS][2];
    for (int seed = 0; seed < DET_SEEDS; seed++) {
        for (int at = 0; at < DET_POINTS; at++) {
            DetInput input = {points[at][0], points[at][1], points[at][2], seed, 0xA5};
            children[seed][at][0] = det_start(scenario, &input);
            input.fill = 0x5A;
            children[seed][at][1] = det_start(scenario, &input);
        }
    }
    for (int seed = 0; seed < DET_SEEDS; seed++) {
        for (int at = 0; at < DET_POINTS; at++) {
            digest[seed][at] = det_finish(children[seed][at][0]);
            if (det_finish(children[seed][at][1]) != digest[seed][at]) {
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
