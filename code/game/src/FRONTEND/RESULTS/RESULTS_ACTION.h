/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Results slice game side helpers: flat cue playback, the record a finished match leaves in the profiles and the per
 * frame step of the results sweep and banner.
 */
#ifndef FRONTEND_RESULTS_ACTION_H
#define FRONTEND_RESULTS_ACTION_H

#include <stdint.h>

#include "audio/s_events.h"

/** Cue ids of the results menu sounds in data/audio/cues.json. */
enum {
    RESULTS_CUE_CONFIRM = 3704,
    RESULTS_CUE_BANNER = 3705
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
 * Records the finished match in the profiles of its humans: kills and deaths, and outside a trial the win of the first row of
 * the table and the medals, which the table then shows. The caller runs it once for each match, before screen 17 opens and
 * before a card is saved.
 */
void G_ResultsRecordMatch(void);

/**
 * Steps the screen 17 opening sweep and the screen 20 results overlay one built frame, refreshing the screen each shows.
 * The overlay plays the winner voice cue on the frame its banner appears.
 */
void G_ResultsFrameTick(void);

#endif
