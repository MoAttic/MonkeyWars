/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cost of the text of a frame (hud_text_frames.h). It prints the digest of 1200 frames, which two builds that draw the same share,
 * then the best and the middle of 25 turns of 600 frames. It is a measurement, not a pass or fail test. Pin it to a core and run two
 * builds in turn: a shared machine changes its speed.
 * usage: bench_hud_text */
#define _POSIX_C_SOURCE 200809L /* clock_gettime */
#include <time.h>

#include "hud_text_frames.h"

enum { TURNS = 25, TURN_FRAMES = 600 };

static double now_ns(void) {
    struct timespec time;
    (void)clock_gettime(CLOCK_MONOTONIC, &time);
    return (double)time.tv_sec * 1e9 + (double)time.tv_nsec;
}

static int ascending(const void *a, const void *b) {
    const double first = *(const double *)a, second = *(const double *)b;
    return (first > second) - (first < second);
}

static void show(const char *what, double turns[TURNS]) {
    qsort(turns, TURNS, sizeof *turns, ascending);
    printf("%-12s best %8.0f ns a frame, middle %8.0f\n", what, turns[0], turns[TURNS / 2]);
}

int main(void) {
    frames_start();
    printf("digest %016llx\n", (unsigned long long)frames_digest_of(0, 1200));
    double match[TURNS], menu[TURNS];
    for (int turn = 0; turn < TURNS; ++turn) {
        const double start = now_ns();
        for (int frame = 0; frame < TURN_FRAMES; ++frame)
            frames_match(turn * TURN_FRAMES + frame, 0);
        const double middle = now_ns();
        for (int frame = 0; frame < TURN_FRAMES; ++frame)
            frames_menu(turn * TURN_FRAMES + frame);
        const double end = now_ns();
        match[turn] = (middle - start) / TURN_FRAMES;
        menu[turn] = (end - middle) / TURN_FRAMES;
    }
    show("match text", match);
    show("menu text", menu);
    R_PluginShutdown();
    return 0;
}
