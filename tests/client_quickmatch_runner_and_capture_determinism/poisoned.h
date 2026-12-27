/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Poisoned runs. Each run is a CTest entry, so every static of the unit under test starts
 * untouched. The process fills its stack and heap with the poison byte, the scenario fills its own
 * records with it, and the digest of what the units gave must be the same for both bytes and differ
 * between the cells of the matrix. A program defines poisoned_suite and this header holds main:
 *   run <matrix> <cell> <byte 0|1> <folder>   writes the digest of one run
 *   check <folder>                            compares every run of every matrix */
#ifndef CLIENT_DETERMINISM_POISONED_H
#define CLIENT_DETERMINISM_POISONED_H

#include "../test_fresh.h"
#include "../test_text.h"
#include "test_check.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#ifdef __has_feature
#if __has_feature(address_sanitizer)
#include <sanitizer/common_interface_defs.h>
#define POISONED_SANITIZED
#endif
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

/* One matrix of a program: the scenario and the cells it runs over. */
typedef struct {
    const char *key;
    Scenario scenario;
    size_t (*cells)(Cell cells[CELLS_MAX]);
    bool with_log; /* adds what the units printed to the digest */
} PoisonedMatrix;

typedef struct {
    const PoisonedMatrix *matrices;
    size_t count;
} PoisonedSuite;

extern const PoisonedSuite poisoned_suite;

/* The folder of the runs, where a scenario may write its own files. */
static const char *poisoned_folder;

/* While a scenario runs its stderr goes into a file. A failure shows that file on the console. */
static FILE *poisoned_log;
static int poisoned_console = -1;

static void Poisoned_ShowLog(void) {
    if (poisoned_console < 0)
        return;
    Test_Check(fflush(stderr) == 0, "the output is flushed");
    (void)dup2(poisoned_console, STDERR_FILENO);
    poisoned_console = -1;
    Test_Check(fseek(poisoned_log, 0, SEEK_SET) == 0, "the log goes back to its start");
    char text[4096];
    size_t got = 0;
    while ((got = fread(text, 1, sizeof text, poisoned_log)) > 0)
        Test_Check(fwrite(text, 1, got, stderr) == (got), "the bytes are written");
}

static void Poisoned_Path(char *path, size_t size, const char *folder, const char *matrix,
                          size_t cell, unsigned byte) {
    Test_Text(path, size, "%s/%s.%zu.%u", folder, matrix, cell, byte);
}

static void Poisoned_Run(const PoisonedMatrix *matrix, const Cell *cell, const char *path) {
    poisoned_log = tmpfile();
    Test_Check(poisoned_log != nullptr && fflush(nullptr) == 0, "a log");
    Test_Check(atexit(Poisoned_ShowLog) == 0, "the log shows on a failure");
#ifdef POISONED_SANITIZED
    __sanitizer_set_death_callback(Poisoned_ShowLog);
#endif
    poisoned_console = dup(STDERR_FILENO);
    Test_Check(poisoned_console >= 0 && dup2(fileno(poisoned_log), STDERR_FILENO) == STDERR_FILENO,
               "the log takes stderr");
#ifdef __GLIBC__
    (void)mallopt(M_PERTURB, cell->poison);
#endif
    Poison_Stack(cell->poison);
    Digest digest = {UINT64_C(0xcbf29ce484222325)};
    matrix->scenario(&digest, cell);
    Test_Check(fflush(stderr) == 0 && dup2(poisoned_console, STDERR_FILENO) == STDERR_FILENO &&
                   close(poisoned_console) == 0,
               "stderr returns");
    poisoned_console = -1;
    Test_Check(fseek(poisoned_log, 0, SEEK_SET) == 0, "the log rewinds");
    char text[4096];
    size_t got = 0;
    do {
        got = fread(text, 1, sizeof text, poisoned_log);
        if (matrix->with_log)
            Digest_Bytes(&digest, text, got);
    } while (got == sizeof text);
    Test_Check(!ferror(poisoned_log), "the log reads");
    Test_Close(poisoned_log);
    Test_FreshWrite(path, &digest.hash, sizeof digest.hash);
}

/** Both poison bytes give one digest for each cell, and no two cells give the same one. */
static void Poisoned_Check(const PoisonedMatrix *matrix, const char *folder) {
    Cell cells[CELLS_MAX];
    const size_t count = matrix->cells(cells);
    uint64_t seen[CELLS_MAX];
    Test_Check(count > 0 && count <= CELLS_MAX, "the cells fit");
    for (size_t i = 0; i < count; ++i) {
        char path[1024];
        uint64_t second = 0;
        Poisoned_Path(path, sizeof path, folder, matrix->key, i, 0);
        Test_FreshRead(path, &seen[i], sizeof seen[i]);
        Poisoned_Path(path, sizeof path, folder, matrix->key, i, 1);
        Test_FreshRead(path, &second, sizeof second);
        Test_Check(second == seen[i], "both poisoned runs give one digest");
        for (size_t j = 0; j < i; ++j)
            Test_Check(seen[j] != seen[i], "distinct inputs give distinct digests");
    }
}

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "check") == 0) {
        for (size_t m = 0; m < poisoned_suite.count; ++m)
            Poisoned_Check(&poisoned_suite.matrices[m], argv[2]);
        return EXIT_SUCCESS;
    }
    Test_Check(argc == 6 && strcmp(argv[1], "run") == 0,
               "usage: run <matrix> <cell> <byte 0|1> <folder>, or check <folder>");
    for (size_t m = 0; m < poisoned_suite.count; ++m) {
        const PoisonedMatrix *matrix = &poisoned_suite.matrices[m];
        if (strcmp(argv[2], matrix->key) != 0)
            continue;
        Cell cells[CELLS_MAX];
        const size_t count = matrix->cells(cells);
        const size_t index = strtoul(argv[3], nullptr, 10);
        const unsigned byte = (unsigned)strtoul(argv[4], nullptr, 10);
        Test_Check(index < count && byte < 2, "the run is one of the matrix");
        Cell cell = cells[index];
        cell.poison = byte ? POISON_SECOND : POISON_FIRST;
        poisoned_folder = argv[5];
        char path[1024];
        Poisoned_Path(path, sizeof path, argv[5], matrix->key, index, byte);
        Poisoned_Run(matrix, &cell, path);
        return EXIT_SUCCESS;
    }
    Test_Check(false, "the matrix is known");
    return EXIT_FAILURE;
}

#endif
