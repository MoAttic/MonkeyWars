/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Determinism of the tick stream: a script of keyboard, mouse and pad input is played at
 * 144 pictures a second into the engine loop, and every tick folds what the game would read into
 * one digest. Each run is a freshly forked process whose memory is filled with a poison byte first.
 * The pipeline has no picture size of its own, so the size scales the mouse motion of the script.
 */
#include <SDL3/SDL_scancode.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif

#include "in_plugin.h"
#include "in_script.h"
#include "pipeline.h"
#include "../test_text.h"

enum { PICTURES = 96, PICTURE_HZ = 144, POISON_STACK = 64 * 1024 };

typedef struct Size {
    int width, height;
} Size;

static const Size sizes[] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
static const uint64_t rates[] = {37, 60, 144, 984};
enum { SIZES = sizeof sizes / sizeof sizes[0], RATES = sizeof rates / sizeof rates[0] };

typedef struct Run {
    uint64_t digest;
    int ticks;
    int poison;
} Run;

/** What one child reports to its parent. */
typedef struct Report {
    uint64_t first, again; /* two runs of one process, the second on a rebuilt pipeline */
    int ticks;
} Report;

static void fold(Run *run, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i) {
        run->digest = (run->digest ^ at[i]) * 1099511628211ull;
    }
}

#define FOLD(run, value) fold((run), &(value), sizeof(value))

/** One game tick: every reader the game has, field by field, so padding never reaches the digest.
 */
static void tick(void *user) {
    Run *run = user;
    ++run->ticks;
    for (int player = 0; player < IN_PLAYERS; ++player) {
        IN_PadFrame pad;
        memset(&pad, run->poison, sizeof pad);
        TEST_CHECK(IN_PadRead(player, &pad) == MOTECH_OK);
        FOLD(run, pad.buttons);
        FOLD(run, pad.stick_x);
        FOLD(run, pad.stick_y);
        FOLD(run, pad.connected);
        const IN_ModernInput input = IN_ModernInputRead(player);
        FOLD(run, input.move.x);
        FOLD(run, input.move.y);
        FOLD(run, input.aim.x);
        FOLD(run, input.aim.y);
        FOLD(run, input.mouse.x);
        FOLD(run, input.mouse.y);
        FOLD(run, input.turn.x);
        FOLD(run, input.turn.y);
        FOLD(run, input.has_sample);
        const uint32_t edges = IN_ConsumeMenuEdges(player);
        FOLD(run, edges);
    }
    MoTechPointerEvent pointer[IN_POINTER_QUEUE];
    memset(pointer, run->poison, sizeof pointer);
    const size_t count = IN_DrainPointerEvents(pointer, IN_POINTER_QUEUE);
    FOLD(run, count);
    for (size_t i = 0; i < count; ++i) {
        const int kind = (int)pointer[i].kind;
        const int button = (int)pointer[i].button;
        FOLD(run, kind);
        FOLD(run, button);
        FOLD(run, pointer[i].wheel);
    }
}

/** The input of one picture. variant moves one key press by a picture, a different input. */
static void script(int picture, Size size, int variant) {
    const float dx = (float)size.width / 97.0f;
    const float dy = (float)size.height / 89.0f;
    if (picture % 7 == 0) {
        Pipe_Motion(picture % 14 ? -dx : dx, picture % 21 ? dy : -dy);
    }
    const int press = 4 + variant;
    if (picture == press || picture == 60) {
        Pipe_Key(SDL_SCANCODE_W, picture == press);
    }
    if (picture == 10 || picture == 30) {
        Pipe_Key(SDL_SCANCODE_A, picture == 10);
    }
    if (picture == 12 || picture == 13) {
        Pipe_Key(SDL_SCANCODE_SPACE, picture == 12);
    }
    if (picture == 20 || picture == 44) {
        Pipe_Button(1, picture == 20);
    }
    if (picture == 33 || picture == 35) {
        Pipe_Key(SDL_SCANCODE_3, picture == 33);
    }
    if (picture == 50 || picture == 56) {
        Pipe_Key(SDL_SCANCODE_TAB, picture == 50);
    }
    if (picture == 70) {
        Pipe_FocusLost();
    }
    if (picture % 8 == 0 || picture == PICTURES - 4) {
        for (int seat = 1; seat < IN_PLAYERS; ++seat) {
            const bool rest = picture >= PICTURES - 4;
            const unsigned buttons = (picture / 8 + seat) % 2
                                         ? (unsigned)IN_PAD_Z | (unsigned)IN_PAD_R
                                         : (unsigned)IN_PAD_START;
            const int x = ((picture + seat * 23) % 161) - 80;
            const int y = ((picture * 3 + seat * 41) % 161) - 80;
            TEST_CHECK(IN_ScriptPad(seat, rest ? 0 : (uint16_t)buttons, rest ? 0 : x,
                                    rest ? 0 : y) == MOTECH_OK);
        }
    }
}

static uint64_t play(uint64_t hz, Size size, int variant, int poison, int *ticks) {
    Run run = {.digest = 1469598103934665603ull, .poison = poison};
    Pipe_Start(hz, tick, &run);
    for (int picture = 0; picture < PICTURES; ++picture) {
        script(picture, size, variant);
        (void)Pipe_Frame(1.0 / PICTURE_HZ);
    }
    Pipe_Stop();
    *ticks = run.ticks;
    return run.digest;
}

/** Fills freed and fresh heap blocks and the stack below the caller with the poison byte. */
static void poison_memory(int poison) {
#ifdef __GLIBC__
    (void)mallopt(M_PERTURB, poison);
#endif
    volatile unsigned char stack[POISON_STACK];
    for (size_t i = 0; i < sizeof stack; ++i) {
        stack[i] = (unsigned char)poison;
    }
    enum { BLOCKS = 64, BLOCK = 4096 };
    void *blocks[BLOCKS];
    for (int i = 0; i < BLOCKS; ++i) {
        blocks[i] = malloc(BLOCK);
        TEST_CHECK(blocks[i] != nullptr);
        memset(blocks[i], poison, BLOCK);
    }
    for (int i = 0; i < BLOCKS; ++i) {
        free(blocks[i]);
    }
}

static Report fresh_run(uint64_t hz, Size size, int variant, int poison) {
    int ends[2];
    TEST_CHECK(pipe(ends) == 0);
    Test_Flush(nullptr);
    const pid_t child = fork();
    TEST_CHECK(child >= 0);
    if (child == 0) {
        (void)close(ends[0]);
        poison_memory(poison);
        Report report = {0};
        int again_ticks = 0;
        report.first = play(hz, size, variant, poison, &report.ticks);
        report.again = play(hz, size, variant, poison, &again_ticks);
        TEST_CHECK(again_ticks == report.ticks);
        TEST_CHECK(write(ends[1], &report, sizeof report) == (ssize_t)sizeof report);
        _exit(EXIT_SUCCESS);
    }
    (void)close(ends[1]);
    Report report = {0};
    TEST_CHECK(read(ends[0], &report, sizeof report) == (ssize_t)sizeof report);
    (void)close(ends[0]);
    int status = 0;
    TEST_CHECK(waitpid(child, &status, 0) == child);
    TEST_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS);
    return report;
}

/** Runs one rate and size under both poisons and returns the digest they share. */
static uint64_t poisoned_pair(uint64_t hz, Size size, int variant) {
    const Report a = fresh_run(hz, size, variant, 0xA5);
    const Report b = fresh_run(hz, size, variant, 0x5A);
    TEST_CHECK(a.first == b.first);
    TEST_CHECK(a.again == a.first && b.again == b.first);
    /* PICTURES pictures at PICTURE_HZ hold this many whole ticks, give or take the last boundary.
     */
    const int due = (int)(hz * PICTURES / PICTURE_HZ);
    TEST_CHECK(a.ticks == b.ticks && a.ticks >= due - 1 && a.ticks <= due);
    return a.first;
}

static void check_rate(uint64_t hz) {
    uint64_t digests[SIZES];
    for (int i = 0; i < SIZES; ++i) {
        digests[i] = poisoned_pair(hz, sizes[i], 0);
        for (int j = 0; j < i; ++j) {
            TEST_CHECK(digests[i] != digests[j]);
        }
    }
}

/** One size: the four rates differ from each other, and so does a script with one press moved. */
static void check_inputs(void) {
    const Size size = sizes[SIZES - 1];
    uint64_t digests[RATES + 1];
    for (int i = 0; i < RATES; ++i) {
        digests[i] = poisoned_pair(rates[i], size, 0);
    }
    digests[RATES] = poisoned_pair(rates[1], size, 6);
    for (int i = 0; i <= RATES; ++i) {
        for (int j = 0; j < i; ++j) {
            TEST_CHECK(digests[i] != digests[j]);
        }
    }
}

int main(int argc, char **argv) {
    TEST_CHECK(argc == 2);
    if (!strcmp(argv[1], "inputs")) {
        check_inputs();
        return EXIT_SUCCESS;
    }
    for (int i = 0; i < RATES; ++i) {
        if (strtoull(argv[1], nullptr, 10) == rates[i]) {
            check_rate(rates[i]);
            return EXIT_SUCCESS;
        }
    }
    (void)fprintf(stderr, "unknown rate %s\n", argv[1]);
    return EXIT_FAILURE;
}
