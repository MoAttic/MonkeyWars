/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cost of the text of a frame (hud_text_frames.h). It prints the digest of 1200 frames, which two builds that draw the same share,
 * then the best and the middle of 25 turns of 600 frames. It is a measurement, not a pass or fail test. Pin it to a core and run two
 * builds in turn: a shared machine changes its speed.
 * usage: bench_hud_text */
#include "hud_text_frames.h"

#include "sys/sys_public.h"

enum { TURNS = 25, TURN_FRAMES = 600 };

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
        const uint64_t start = Sys_Nanoseconds();
        for (int frame = 0; frame < TURN_FRAMES; ++frame)
            frames_match(turn * TURN_FRAMES + frame, 0);
        const uint64_t middle = Sys_Nanoseconds();
        for (int frame = 0; frame < TURN_FRAMES; ++frame)
            frames_menu(turn * TURN_FRAMES + frame);
        const uint64_t end = Sys_Nanoseconds();
        match[turn] = (double)(middle - start) / TURN_FRAMES;
        menu[turn] = (double)(end - middle) / TURN_FRAMES;
    }
    show("match text", match);
    show("menu text", menu);
    R_PluginShutdown();
    return 0;
}
