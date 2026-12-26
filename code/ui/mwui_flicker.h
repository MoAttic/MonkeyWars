/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file mwui_flicker.h
 * @brief The static of a standing menu pane: uneven bursts of dips, one step a built menu frame.
 *
 * A pane rests. A wait of MWUI_FLICKER_WAIT_TICKS passes, then every tick has MWUI_FLICKER_CHANCE chances in a hundred to
 * start a burst of one to three dips. A sharp dip is there for one or two ticks and close to the full depth, or the eye
 * misses it. At most one dip of a burst is slow: it rises
 * fast to its own depth and dies away slower. After the last one the pane rests again and the wait starts over. A pane that
 * arrives waits first, so it stands calm. Measured on the original: 11 bursts of 7 to 25 frames at 60 a second, one about
 * every three and a half seconds. The depth steps with the ticks at every render rate, or a sharp dip would blur. Pure C, no
 * clock and no renderer.
 */
#ifndef MWUI_FLICKER_H
#define MWUI_FLICKER_H

#include <stdbool.h>
#include <stdint.h>

enum {
    MWUI_FLICKER_DIPS = 3,        /* the most dips of one burst */
    MWUI_FLICKER_WAIT_TICKS = 45, /* the ticks a pane rests before a burst can start */
    MWUI_FLICKER_CHANCE = 2,      /* of 100: the chance of each tick past the wait */
    MWUI_FLICKER_SHARP_LEAST = 1, /* ticks of the shortest sharp dip, the longest has one more */
    MWUI_FLICKER_SLOW_LEAST = 4,  /* ticks of the shortest slow dip */
    MWUI_FLICKER_SLOW_SPAN = 5,   /* a slow dip takes the least and up to this many less one more */
    MWUI_FLICKER_GAP_SPAN = 3,    /* between two dips lie up to this many ticks less one */
    MWUI_FLICKER_SHARP_DEPTH_LEAST = 94, /* of 100: the shallowest sharp dip. The deepest dip is 100 */
    MWUI_FLICKER_SLOW_DEPTH_LEAST = 35   /* of 100: the shallowest slow dip */
};

typedef struct {
    uint32_t seed; /* the state of the pane's own random stream, never zero */
    int wait;      /* ticks left before a burst can start */
    int dips;      /* dips of the burst that have not ended */
    int slow;      /* the dip of the burst that is slow, counted down as dips is, 0 for none */
    int gap;       /* ticks left before the next dip */
    int length;    /* ticks of the dip that runs, 0 for none */
    int at;        /* the tick of that dip */
    float peak;    /* its depth */
    float depth;   /* the depth at this tick, 0 at rest and at most 1 */
} MwuiFlicker;

/* Puts a pane at rest with its whole wait ahead. A seed of 0 is taken as 1. */
void mwui_flicker_reset(MwuiFlicker *flicker, uint32_t seed);

/* One tick. True on a tick a dip starts, which the menu sounds. */
bool mwui_flicker_step(MwuiFlicker *flicker);

#endif
