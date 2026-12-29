/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file mwui_flicker.h
 * @brief The static of a menu pane: bursts of short dips at uneven gaps, one step a built menu frame.
 *
 * The cartridge's own rule. A burst has one to five dips. Each dips the glass for one tick, to a depth of its own, and the glass
 * is back at rest for the up to two ticks until the next. After a burst the pane rests for MWUI_FLICKER_REST_TICKS, and from then
 * on every tick has MWUI_FLICKER_CHANCE chances in a hundred to start the next one. Every dip crackles.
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
    MWUI_FLICKER_SPACING_MOST = 3, /* ticks from one dip to the next, 1 at least */
    MWUI_FLICKER_REST_TICKS = 50,  /* ticks a pane rests after a burst before the next can start */
    MWUI_FLICKER_CHANCE = 2,       /* of 100: the chance of each tick past the rest */
    MWUI_FLICKER_DROP_LEAST = 30,  /* what a dip takes off the light of a pane, of 255, at least */
    MWUI_FLICKER_DROP_MOST = 69    /* and at most, which is a depth of 1 */
};

typedef struct {
    uint32_t seed;                      /* the state of the pane's own random stream, never zero */
    int wait;                           /* ticks of rest left before a burst can start */
    int count;                          /* the dips of the running burst, 0 at rest */
    int at;                             /* the dip that was reached last */
    int spacing[MWUI_FLICKER_DIPS];     /* ticks from a dip to the next */
    float depths[MWUI_FLICKER_DIPS];    /* how deep each dip is */
    float depth;                        /* the depth at this tick, 0 at rest and at most 1 */
} MwuiFlicker;

/* Puts a pane at rest. A burst can start on any tick from here on. A seed of 0 is taken as 1. */
void mwui_flicker_reset(MwuiFlicker *flicker, uint32_t seed);

/* Starts the burst of steel that lands, with its first dip on this tick. */
void mwui_flicker_land(MwuiFlicker *flicker);

/* Tells whether a burst runs. */
bool mwui_flicker_runs(const MwuiFlicker *flicker);

/* One tick. True on the tick of a dip, which the menu sounds. */
bool mwui_flicker_step(MwuiFlicker *flicker);

#endif
