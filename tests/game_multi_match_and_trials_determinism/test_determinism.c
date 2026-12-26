/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs one scenario in fresh child processes, each with its stack and heap filled with one byte
 * before the game code runs, and requires every run to give the same digest. The parent never runs
 * game code, so each child starts from the static state of a boot. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "determinism.h"
#include "../test_text.h"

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

/** Runs a scenario in a child whose memory is poisoned with one byte and returns its digest. */
static Digest run_poisoned(void (*scenario)(Digest *), unsigned char fill) {
    int channel[2];
    Test_Check(pipe(channel) == 0, "a pipe opens");
    Test_Flush(NULL);
    const pid_t child = fork();
    Test_Check(child >= 0, "a child starts");
    if (child == 0) {
        Digest digest = {.hash = 0xcbf29ce484222325ULL};
        (void)close(channel[0]);
        s_fill = fill;
        poison_heap();
        Poison_Stack();
        scenario(&digest);
        const ssize_t written = write(channel[1], &digest, sizeof digest);
        Test_Flush(NULL);
        _exit(written == (ssize_t)sizeof digest ? EXIT_SUCCESS : EXIT_FAILURE);
    }
    (void)close(channel[1]);
    Digest digest = {0};
    const ssize_t got = read(channel[0], &digest, sizeof digest);
    (void)close(channel[0]);
    int status = 0;
    Test_Check(waitpid(child, &status, 0) == child, "the child is collected");
    Test_Check(WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS,
               "the poisoned run passes its checks");
    Test_Check(got == (ssize_t)sizeof digest && digest.bytes > 0,
               "the poisoned run reports a digest");
    return digest;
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
    static const unsigned char fills[] = {0xA5, 0x5A, 0xA5};

    Test_Check(argc == 2, "one scenario is named");
    for (size_t i = 0; i < sizeof scenarios / sizeof scenarios[0]; i++) {
        if (strcmp(argv[1], scenarios[i].name) != 0) {
            continue;
        }
        const Digest first = run_poisoned(scenarios[i].run, fills[0]);
        for (size_t run = 1; run < sizeof fills; run++) {
            const Digest next = run_poisoned(scenarios[i].run, fills[run]);
            Test_Check(next.hash == first.hash && next.bytes == first.bytes,
                       "every poisoned run gives the same digest");
        }
        (void)printf("%s: digest %016llx over %zu bytes\n", scenarios[i].name,
                     (unsigned long long)first.hash, first.bytes);
        return EXIT_SUCCESS;
    }
    Test_Check(false, "the scenario is known");
    return EXIT_FAILURE;
}
