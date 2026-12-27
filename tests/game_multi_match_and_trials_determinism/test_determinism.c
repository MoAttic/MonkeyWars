/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs one scenario with its stack and heap filled with one byte before the game code runs, and
 * checks that every run gave the same digest. Each run is a process of its own, so it starts from
 * the static state of a boot. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_fresh.h"
#include "../test_text.h"
#include "determinism.h"

enum { STACK_BYTES = 256 * 1024, HEAP_BLOCKS = 8, HEAP_STEP = 4096 };

static unsigned char s_fill;

void Digest_Add(Digest *digest, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; i++) {
        digest->hash = (digest->hash ^ bytes[i]) * 0x100000001b3ULL;
    }
    digest->bytes += size;
}

unsigned char Poison_Fill(void) {
    return s_fill;
}

__attribute__((noinline)) void Poison_Stack(void) {
    volatile unsigned char stack[STACK_BYTES];
    for (size_t i = 0; i < sizeof stack; i++) {
        stack[i] = s_fill;
    }
}

void Poison_Buffer(void *buffer, size_t size) {
    memset(buffer, s_fill, size);
}

/** Fills and frees blocks of several sizes, so a later allocation the game does not clear reads the
 * poison byte. */
static void poison_heap(void) {
    void *blocks[HEAP_BLOCKS];
    for (size_t i = 0; i < HEAP_BLOCKS; i++) {
        blocks[i] = malloc((i + 1) * HEAP_STEP);
        Test_Check(blocks[i] != NULL, "the poison blocks are allocated");
        Poison_Buffer(blocks[i], (i + 1) * HEAP_STEP);
    }
    for (size_t i = 0; i < HEAP_BLOCKS; i++) {
        free(blocks[i]);
    }
}

/** Runs a scenario on memory poisoned with one byte and writes its digest. */
static void run_poisoned(void (*scenario)(Digest *), unsigned char fill, const char *path) {
    Digest digest = {.hash = 0xcbf29ce484222325ULL};
    s_fill = fill;
    poison_heap();
    Poison_Stack();
    scenario(&digest);
    Test_Check(digest.bytes > 0, "the poisoned run reports a digest");
    Test_FreshWrite(path, &digest, sizeof digest);
}

/** Every run of a scenario gave the same digest. */
static void check_digests(const char *name, char **paths, int count) {
    Digest first = {0};
    Test_FreshRead(paths[0], &first, sizeof first);
    Test_Check(first.bytes > 0, "the poisoned run reports a digest");
    for (int run = 1; run < count; run++) {
        Digest next = {0};
        Test_FreshRead(paths[run], &next, sizeof next);
        Test_Check(next.hash == first.hash && next.bytes == first.bytes,
                   "every poisoned run gives the same digest");
    }
    (void)printf("%s: digest %016llx over %zu bytes\n", name, (unsigned long long)first.hash,
                 first.bytes);
}

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(Digest *);
    } scenarios[] = {
        {"lifecycle", Scenario_Lifecycle},    {"frag_tag", Scenario_FragTag},
        {"clock_views", Scenario_ClockViews}, {"scoring", Scenario_Scoring},
        {"limits", Scenario_Limits},          {"scoreboard", Scenario_Scoreboard},
        {"end_reason", Scenario_EndReason},   {"awards", Scenario_Awards},
        {"trials", Scenario_Trials},
    };

    Test_Check(argc > 3, "usage: <scenario> run <fill> <file>, or <scenario> check <file>...");
    if (strcmp(argv[2], "check") == 0) {
        check_digests(argv[1], argv + 3, argc - 3);
        return EXIT_SUCCESS;
    }
    for (size_t i = 0; i < sizeof scenarios / sizeof scenarios[0]; i++) {
        if (strcmp(argv[1], scenarios[i].name) != 0) {
            continue;
        }
        Test_Check(argc == 5 && strcmp(argv[2], "run") == 0, "a run names its fill and its file");
        run_poisoned(scenarios[i].run, (unsigned char)strtoul(argv[3], NULL, 0), argv[4]);
        Test_Flush(NULL);
        /* The game keeps what it allocates until the process ends. */
        _Exit(EXIT_SUCCESS);
    }
    Test_Check(false, "the scenario is known");
    return EXIT_FAILURE;
}
