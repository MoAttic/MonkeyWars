/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Poisoned fresh runs. A scenario runs in a forked process, so every static of the unit under test
 * starts untouched. The process fills its stack and heap with the poison byte, the scenario fills
 * its own records with it, and the digest of what the units gave must be the same for both bytes
 * and differ between the cells of the matrix. */
#ifndef CLIENT_DETERMINISM_POISONED_H
#define CLIENT_DETERMINISM_POISONED_H

#include "../test_text.h"
#include "test_check.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif

enum { POISON_FIRST = 0xA5, POISON_SECOND = 0x5A, STACK_SCRUB = 65536, CELLS_MAX = 16 };
enum { MATRIX_SIZES = 4, MATRIX_RATES = 4 };

typedef struct {
    uint64_t seed;
    int width, height, hz;
    unsigned char poison;
} Cell;

typedef struct {
    uint64_t hash;
} Digest;

typedef void (*Scenario)(Digest *digest, const Cell *cell);

/** The odd tick rates of the matrix. */
static inline int Matrix_Rate(size_t index) {
    static const int rates[MATRIX_RATES] = {37, 60, 144, 984};
    return rates[index];
}

/** Every odd resolution at every odd tick rate. */
static inline size_t Matrix_Fill(Cell cells[CELLS_MAX]) {
    static const int sizes[MATRIX_SIZES][2] = {
        {20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    size_t count = 0;
    for (size_t size = 0; size < MATRIX_SIZES; ++size)
        for (size_t rate = 0; rate < MATRIX_RATES; ++rate)
            cells[count++] =
                (Cell){.width = sizes[size][0], .height = sizes[size][1], .hz = Matrix_Rate(rate)};
    return count;
}

/** FNV-1a over the bytes. */
static inline void Digest_Bytes(Digest *digest, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i)
        digest->hash = (digest->hash ^ at[i]) * UINT64_C(0x100000001b3);
}

static inline void Digest_Int(Digest *digest, int64_t value) {
    Digest_Bytes(digest, &value, sizeof value);
}

static inline void Digest_Text(Digest *digest, const char *text) {
    Digest_Bytes(digest, text, strlen(text) + 1);
}

/** Tells whether every byte still holds the poison, so a refusal wrote nothing. */
static inline bool Poison_Untouched(const void *bytes, size_t size, unsigned char poison) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i)
        if (at[i] != poison)
            return false;
    return true;
}

[[gnu::noinline]] static void Poison_Stack(unsigned char poison) {
    volatile unsigned char stack[STACK_SCRUB];
    for (size_t i = 0; i < sizeof stack; ++i)
        stack[i] = poison;
}

/**
 * Runs the scenario in a fresh process. Its stderr goes to a file, which is printed when the
 * process fails.
 *
 * @param scenario The scenario.
 * @param cell Its inputs and poison byte.
 * @param with_log Adds what the units printed to the digest.
 * @return The digest.
 */
static inline uint64_t Poisoned_Run(Scenario scenario, const Cell *cell, bool with_log) {
    FILE *log = tmpfile();
    int ends[2];
    Test_Check(log != nullptr && pipe(ends) == 0, "a log and a pipe");
    Test_Check(fflush(nullptr) == 0, "nothing buffered crosses the fork");
    const pid_t child = fork();
    Test_Check(child >= 0, "a fresh process");
    if (child == 0) {
        Test_Check(dup2(fileno(log), STDERR_FILENO) == STDERR_FILENO, "the log takes stderr");
#ifdef __GLIBC__
        (void)mallopt(M_PERTURB, cell->poison);
#endif
        Poison_Stack(cell->poison);
        Digest digest = {UINT64_C(0xcbf29ce484222325)};
        scenario(&digest, cell);
        Test_Check(write(ends[1], &digest.hash, sizeof digest.hash) == (ssize_t)sizeof digest.hash,
                   "digest sent");
        exit(EXIT_SUCCESS);
    }
    (void)close(ends[1]);
    Digest digest = {0};
    const bool sent =
        read(ends[0], &digest.hash, sizeof digest.hash) == (ssize_t)sizeof digest.hash;
    (void)close(ends[0]);
    int status = 0;
    const bool passed = waitpid(child, &status, 0) == child && WIFEXITED(status) &&
                        WEXITSTATUS(status) == 0 && sent;
    Test_Check(fseek(log, 0, SEEK_SET) == 0, "the log rewinds");
    char text[4096];
    size_t got = 0;
    do {
        got = fread(text, 1, sizeof text, log);
        if (!passed)
            Test_Check(fwrite(text, 1, got, stderr) == got, "the log is shown");
        else if (with_log)
            Digest_Bytes(&digest, text, got);
    } while (got == sizeof text);
    Test_Check(!ferror(log), "the log reads");
    Test_Close(log);
    Test_Check(passed, "the scenario passed in its own process");
    return digest.hash;
}

/** Both poison bytes give one digest for each cell, and no two cells give the same one. */
static inline void Poisoned_Check(Scenario scenario, const Cell *cells, size_t count,
                                  bool with_log) {
    uint64_t seen[CELLS_MAX];
    Test_Check(count <= CELLS_MAX, "the cells fit");
    for (size_t i = 0; i < count; ++i) {
        Cell cell = cells[i];
        cell.poison = POISON_FIRST;
        seen[i] = Poisoned_Run(scenario, &cell, with_log);
        cell.poison = POISON_SECOND;
        Test_Check(Poisoned_Run(scenario, &cell, with_log) == seen[i],
                   "both poisoned runs give one digest");
        for (size_t j = 0; j < i; ++j)
            Test_Check(seen[j] != seen[i], "distinct inputs give distinct digests");
    }
}

#endif
