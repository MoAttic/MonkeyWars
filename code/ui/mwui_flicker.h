/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file mwui_flicker.h
 * @brief The static of a menu pane: bursts of short dips at uneven gaps.
 *
 * The cartridge's own rule, in seconds. A burst has one to five dips. Each dips the glass to a depth of its own and is a
 * straight ramp down and up again, MWUI_FLICKER_DIP_SECONDS to each side of its deepest point. After a burst the pane rests for
 * MWUI_FLICKER_REST_SECONDS, and from then on the next one comes by chance, after MWUI_FLICKER_WAIT_SECONDS on average. Every
 * dip crackles.
 *
 * Steel panels that land start a burst of MWUI_FLICKER_LAND_DIPS at once. The thud stands for its first dip, so only the ones
 * after it crackle. Pure C, no clock and no renderer.
 */
#ifndef MWUI_FLICKER_H
#define MWUI_FLICKER_H

#include <stdbool.h>
#include <stdint.h>

enum {
    MWUI_FLICKER_DIPS = 5,         /* the most dips of one burst */
    MWUI_FLICKER_LAND_DIPS = 4,    /* the dips of the burst steel lands with */
    MWUI_FLICKER_SPACING_MOST = 3, /* from one dip to the next, in lengths of a dip, 1 at least */
    MWUI_FLICKER_DROP_LEAST = 30,  /* what a dip takes off the light of a pane, of 255, at least */
    MWUI_FLICKER_DROP_MOST = 69    /* and at most, which is a depth of 1 */
};

#define MWUI_FLICKER_DIP_SECONDS (2.0 / 60.0)
#define MWUI_FLICKER_REST_SECONDS (100.0 / 60.0)
#define MWUI_FLICKER_WAIT_SECONDS (100.0 / 60.0)

typedef struct {
    uint32_t seed;                   /* the state of the pane's own random stream, never zero */
    double now;                      /* the time the pane has stood */
    double next;                     /* when the next burst starts */
    bool waits;                      /* next is set */
    int count;                       /* the dips of the running burst, 0 at rest */
    int heard;                       /* the dips that have been reached */
    double at[MWUI_FLICKER_DIPS];    /* when each dip is at its deepest */
    float depths[MWUI_FLICKER_DIPS]; /* how deep each dip is */
} MwuiFlicker;

/* Puts a pane at rest. A burst can start at any time from here on. A seed of 0 is taken as 1. */
void mwui_flicker_reset(MwuiFlicker *flicker, uint32_t seed);

/* Starts the burst of steel that lands, with its first dip now. */
void mwui_flicker_land(MwuiFlicker *flicker);

/* Tells whether a burst runs. */
bool mwui_flicker_runs(const MwuiFlicker *flicker);

/* Moves the pane by a time. True when it reached a dip, which the menu sounds. */
bool mwui_flicker_step(MwuiFlicker *flicker, double seconds);

/* The depth of the static a time before the newest step, 0 at rest and at most 1. */
float mwui_flicker_depth(const MwuiFlicker *flicker, double lag);

#endif
