/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file mwui_flicker.h
 * @brief The static of a standing menu pane: one even pulse at uneven gaps, one step a built menu frame.
 *
 * A pulse rises for MWUI_FLICKER_RISE_TICKS to its full depth and falls for as long, 8 frames each way at 60 a second.
 * From the start of one pulse to the start of the next lie 237 to 335 frames of the original (10022 to 10259 and 10259 to
 * 10509 on Options, 9130 to 9465 on the controller setup). A pane that arrives waits a whole gap first, so it stands calm. The depths are the measured ones of the ticks, and the scene blends two ticks for a
 * render between them, so a pulse is smooth at any render rate. Pure C, no clock and no renderer.
 */
#ifndef MWUI_FLICKER_H
#define MWUI_FLICKER_H

#include <stdbool.h>
#include <stdint.h>

enum {
    MWUI_FLICKER_RISE_TICKS = 4,   /* from rest to the peak, and from the peak to rest */
    MWUI_FLICKER_GAP_LEAST = 119,  /* ticks from one start to the next, at least */
    MWUI_FLICKER_GAP_MOST = 168    /* and at most */
};

typedef struct {
    uint32_t seed; /* the state of the pane's own random stream, never zero */
    int wait;      /* ticks of rest left before the next pulse */
    int gap;       /* ticks of the gap the running pulse opened */
    int at;        /* the tick of the running pulse, 0 at rest */
    float depth;   /* the depth at this tick, 0 at rest and 1 at the peak */
} MwuiFlicker;

/* Puts a pane at rest with a whole gap ahead. A seed of 0 is taken as 1. */
void mwui_flicker_reset(MwuiFlicker *flicker, uint32_t seed);

/* One tick. True on the tick a pulse starts, which the menu sounds. */
bool mwui_flicker_step(MwuiFlicker *flicker);

#endif
