/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Select slice audio helpers over the native event API in audio/s_events.h.
 */
#ifndef SELECT_EVENTS_H
#define SELECT_EVENTS_H

#include <stdint.h>

#include "audio/s_events.h"

/**
 * Plays one flat, non spatial menu cue through S_EventPlay.
 * @param cue Cue identifier from data/audio/cues.json.
 * @return MOTECH_OK or the negative MoTechStatus S_EventPlay returned.
 */
static inline int Select_PlayCue(uint32_t cue) {
    const S_EventSource source = {.position = {0.0f, 0.0f, 0.0f}, .gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false};
    return S_EventPlay(cue, &source, nullptr);
}

/**
 * Starts the menu music track and lifts any gain override left by a previous screen.
 * @param track Music track identifier from data/audio/cues.json.
 * @return MOTECH_OK or the negative MoTechStatus S_MusicTrack returned.
 */
static inline int Select_MenuMusic(uint32_t track) {
    return S_MusicTrack(track, 1.0f, true);
}

#endif
