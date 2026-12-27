/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A scenario feeds its results into a digest. Each run is a process of its own, so every run starts
 * from the same globals. The run fills its stack and the scenario's buffers with a poison byte, so
 * a result that reads memory nobody wrote gives another digest under another byte. */
#ifndef DETERMINISM_H
#define DETERMINISM_H

#include "../test_fresh.h"
#include "../test_text.h"
#include "test_check.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct Digest {
    uint64_t hash;
    int poison;
    uint32_t state;
} Digest;

typedef void (*Scenario)(Digest *digest);

typedef struct ScreenSize {
    int width;
    int height;
} ScreenSize;

static const ScreenSize k_sizes[] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
static const int k_tickRates[] = {1, 37, 60, 984};

#define COUNT_OF(array) ((int)(sizeof(array) / sizeof((array)[0])))

static inline void digest_bytes(Digest *digest, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; i++) {
        digest->hash = (digest->hash ^ at[i]) * 0x100000001b3ULL;
    }
}

static inline void digest_int(Digest *digest, int64_t value) {
    digest_bytes(digest, &value, sizeof value);
}

static inline void digest_float(Digest *digest, float value) {
    digest_bytes(digest, &value, sizeof value);
}

/* The inputs of a scenario: a xorshift stream of its own, so the game's generators stay untouched.
 */
static inline uint32_t next_input(Digest *digest) {
    uint32_t x = digest->state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    digest->state = x;
    return x;
}

/* A float from -range to range in steps of range / 1000. */
static inline float next_float(Digest *digest, float range) {
    return (float)((int)(next_input(digest) % 2001u) - 1000) * (range / 1000.0f);
}

__attribute__((noinline)) static void poison_stack(int poison) {
    volatile unsigned char frame[65536];
    for (size_t i = 0; i < sizeof frame; i++) {
        frame[i] = (unsigned char)poison;
    }
}

/* The runs of one scenario: the first poison byte twice, which shows a run repeats, every other
 * byte, and last another seed, which has to give another digest. */
static const struct {
    int poison;
    uint32_t seed;
} k_runs[] = {{0x00, 1u}, {0x00, 1u}, {0xAA, 1u}, {0x55, 1u}, {0xFF, 1u}, {0xAA, 0x9e3779b9u}};

typedef struct DeterminismCase {
    const char *key;
    Scenario run;
    const char *what;
} DeterminismCase;

#define CASE(scenario, what) {#scenario, scenario, what}

/* The digest the entry of one run wrote. */
static inline uint64_t run_digest(const char *folder, const char *key, int index) {
    char path[1024];
    Test_Text(path, sizeof path, "%s/%s.%d", folder, key, index);
    uint64_t hash = 0;
    Test_FreshRead(path, &hash, sizeof hash);
    return hash;
}

/* "run <key> <index> <folder>" runs one scenario and writes its digest, each in a CTest entry and
 * so a process of its own. "check <key> <folder>" requires that repeated runs under other poison
 * bytes agree and that other inputs give another digest. */
static inline int determinism_main(int argc, char **argv, const DeterminismCase *cases, int count) {
    for (int c = 0; argc > 3 && c < count; c++) {
        if (strcmp(argv[2], cases[c].key) != 0) {
            continue;
        }
        if (argc == 4 && strcmp(argv[1], "check") == 0) {
            const uint64_t first = run_digest(argv[3], argv[2], 0);
            for (int i = 1; i < COUNT_OF(k_runs) - 1; i++) {
                Test_Check(run_digest(argv[3], argv[2], i) == first, cases[c].what);
            }
            Test_Check(run_digest(argv[3], argv[2], COUNT_OF(k_runs) - 1) != first,
                       "the digest follows the inputs");
            return 0;
        }
        const int index = argc == 5 ? (int)strtol(argv[3], NULL, 10) : -1;
        Test_Check(strcmp(argv[1], "run") == 0 && index >= 0 && index < COUNT_OF(k_runs),
                   "a run names one of the runs");
        Digest digest = {0xcbf29ce484222325ULL, k_runs[index].poison, k_runs[index].seed};
        poison_stack(digest.poison);
        cases[c].run(&digest);
        char path[1024];
        Test_Text(path, sizeof path, "%s/%s.%d", argv[4], argv[2], index);
        Test_FreshWrite(path, &digest.hash, sizeof digest.hash);
        Test_Check(fflush(NULL) == 0, "the streams flush");
        /* The game keeps what it allocates until the process ends. */
        _Exit(0);
    }
    (void)fprintf(stderr, "usage: %s run <case> <index> <folder> | check <case> <folder>\n",
                  argv[0]);
    return 1;
}

#endif
