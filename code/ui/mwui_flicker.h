/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file mwui_flicker.h
 * @brief The static of a standing menu pane: the cartridge's flicker, one step a built menu frame.
 *
 * A pane rests at full light. A wait of MWUI_FLICKER_WAIT_TICKS passes, then every tick has MWUI_FLICKER_CHANCE chances
 * in a hundred to start a burst of one to five pulses. A pulse is one tick of dimmed light, held one to three ticks. After
 * the last one the pane rests again and the wait starts over. Pure C, no clock and no renderer.
 */
#ifndef MWUI_FLICKER_H
#define MWUI_FLICKER_H

#include <stdbool.h>
#include <stdint.h>

enum {
    MWUI_FLICKER_PULSES = 5,      /* the most pulses of one burst */
    MWUI_FLICKER_WAIT_TICKS = 50, /* the ticks a pane rests before a burst can start again */
    MWUI_FLICKER_CHANCE = 2,      /* of 100: the chance of each tick past the wait */
    MWUI_FLICKER_REST = 110,      /* the alpha of the pane at rest */
    MWUI_FLICKER_DIP_LEAST = 30,  /* the least a pulse takes from the rest alpha */
    MWUI_FLICKER_DIP_SPAN = 40,   /* a pulse takes the least and up to this many less one more */
    MWUI_FLICKER_BURST_OPENED = 4 /* the pulses a pane shows as soon as it has finished opening */
};

typedef struct {
    uint32_t seed;                  /* the state of the pane's own random stream, never zero */
    bool running;                   /* a burst runs */
    int wait;                       /* ticks left before a burst can start */
    int at;                         /* the pulse of the burst that runs */
    int count;                      /* the pulses of the burst */
    int hold[MWUI_FLICKER_PULSES];  /* ticks each pulse still holds */
    int value[MWUI_FLICKER_PULSES]; /* the alpha of each pulse */
    int alpha;                      /* the alpha the pane draws at this tick, of MWUI_FLICKER_REST */
} MwuiFlicker;

/* Puts a pane at rest with no wait left. A seed of 0 is taken as 1. */
void mwui_flicker_reset(MwuiFlicker *flicker, uint32_t seed);

/* Starts a burst of pulses at once, its first one drawn this tick. 1 to MWUI_FLICKER_PULSES pulses. */
void mwui_flicker_burst(MwuiFlicker *flicker, int pulses);

/* One tick. True on a tick a new pulse starts, which the menu sounds. */
bool mwui_flicker_step(MwuiFlicker *flicker);

/* The share of its light the pane keeps this tick: 1 at rest. */
float mwui_flicker_level(const MwuiFlicker *flicker);

#endif
