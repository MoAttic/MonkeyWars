/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Results slice game side helpers: flat cue playback and the next game countdown.
 */
#ifndef FRONTEND_RESULTS_ACTION_H
#define FRONTEND_RESULTS_ACTION_H

#include <stdint.h>

#include "audio/s_events.h"

/** Cue ids of the results menu sounds in data/audio/cues.json. */
enum {
    RESULTS_CUE_CONFIRM = 3704,
    RESULTS_CUE_BANNER = 3705,
    RESULTS_CUE_MOVE = 3708,
    RESULTS_CUE_CLICK = 3709
};

/**
 * Plays one flat, non spatial menu cue.
 * @param cue Cue id from data/audio/cues.json.
 * @return MOTECH_OK or the status S_EventPlay refused with.
 */
static inline int Results_PlayFlat(uint32_t cue) {
    const S_EventSource flat = {.position = {0.0f, 0.0f, 0.0f}, .gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false};
    return S_EventPlay(cue, &flat, nullptr);
}

/**
 * Starts the next game countdown shown on screens 17 and 18.
 * @param seconds Whole seconds until the next game starts, or a negative value for none.
 */
void G_ResultsCountdownBegin(int seconds);

/**
 * Advances the next game countdown and refreshes the open results screen.
 * @param elapsed_ms Milliseconds since the previous tick.
 * @return Non-zero when the countdown reached zero and the next game was started.
 */
int G_ResultsCountdownTick(uint32_t elapsed_ms);

#endif
