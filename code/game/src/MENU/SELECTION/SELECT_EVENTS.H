/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Select slice audio helpers over the native event API in audio/s_events.h.
 */
#ifndef SELECT_EVENTS_H
#define SELECT_EVENTS_H

#include <stdint.h>

#include "audio/s_events.h"

/** Screen owner of the pause TAB console and of the Game options page, the parents that edit live bots. */
enum { SELECT_PARENT_TAB_CONSOLE = 22, SELECT_PARENT_GAME_OPTIONS = 20005 };

/**
 * Tells whether a parent screen owner edits live bots instead of a match setup.
 * @param owner Screen owner of the previous screen.
 * @return Non-zero for the TAB console or the Game options page.
 */
static inline int Select_IsTabBotParent(int owner) {
    return owner == SELECT_PARENT_TAB_CONSOLE || owner == SELECT_PARENT_GAME_OPTIONS;
}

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
