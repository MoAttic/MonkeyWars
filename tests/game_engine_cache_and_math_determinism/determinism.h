/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A scenario feeds its results into a digest. Each run is a forked child, so every run starts from
 * the same globals. The child fills its stack and the scenario's buffers with a poison byte, so a
 * result that reads memory nobody wrote gives another digest under another byte. */
#ifndef DETERMINISM_H
#define DETERMINISM_H

#include "test_check.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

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

static inline uint64_t fresh_run(Scenario scenario, int poison, uint32_t seed) {
    int ends[2];
    Test_Check(pipe(ends) == 0, "a pipe opens");
    Test_Check(fflush(NULL) == 0, "the streams flush");
    const pid_t child = fork();
    Test_Check(child >= 0, "a run forks");
    if (child == 0) {
        Digest digest = {0xcbf29ce484222325ULL, poison, seed};
        poison_stack(poison);
        scenario(&digest);
        const ssize_t written = write(ends[1], &digest.hash, sizeof digest.hash);
        _exit(written == (ssize_t)sizeof digest.hash ? 0 : 1);
    }
    close(ends[1]);
    uint64_t hash = 0;
    const ssize_t got = read(ends[0], &hash, sizeof hash);
    close(ends[0]);
    int status = 0;
    Test_Check(waitpid(child, &status, 0) == child, "a run is waited for");
    Test_Check(WIFEXITED(status) && WEXITSTATUS(status) == 0 && got == (ssize_t)sizeof hash,
               "a run finishes");
    return hash;
}

/* Repeated runs under other poison bytes agree, and other inputs give another digest. */
static inline void check_deterministic(const char *name, Scenario scenario) {
    static const int poisons[] = {0x00, 0xAA, 0x55, 0xFF};
    const uint64_t first = fresh_run(scenario, poisons[0], 1u);
    for (int i = 0; i < COUNT_OF(poisons); i++) {
        Test_Check(fresh_run(scenario, poisons[i], 1u) == first, name);
    }
    Test_Check(fresh_run(scenario, poisons[1], 0x9e3779b9u) != first,
               "the digest follows the inputs");
}

#endif
