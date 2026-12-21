/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Native game audio event and music track API over S_AudioApi and S_MusicPlay.
 */
#ifndef S_EVENTS_H
#define S_EVENTS_H

#include <stdbool.h>
#include <stdint.h>

#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Spatial and gain parameters for one audio event voice.
 */
typedef struct S_EventSource {
    float position[3];
    float gain;
    float pitch;
    int player;
    bool spatial;
} S_EventSource;

/**
 * Starts one sound cue defined in data/audio/cues.json.
 * @param cue Numeric cue identifier.
 * @param source Gain, pitch, player, and spatial coordinates.
 * @param voice Optional destination receiving the allocated voice handle.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an unknown cue, or MOTECH_ERR_INVALID.
 */
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice);

/**
 * Stops a playing event voice.
 * @param voice Voice handle returned by S_EventPlay.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
int S_EventStop(uint32_t voice);

/**
 * Queries whether an event voice is active.
 * @param voice Voice handle returned by S_EventPlay.
 * @return Non-zero while active, 0 when stopped or unknown.
 */
int S_EventState(uint32_t voice);

/**
 * Updates spatial position, gain, or pitch on an active voice.
 * @param voice Voice handle returned by S_EventPlay.
 * @param source Updated source parameters.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
int S_EventSet(uint32_t voice, const S_EventSource *source);

/**
 * Plays a numbered music track from data/audio/cues.json via S_MusicPlay.
 * @param track Numeric music track identifier.
 * @param gain Linear track gain from 0.0 to 1.0.
 * @param loop True to loop playback continuously.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
int S_MusicTrack(uint32_t track, float gain, bool loop);

/**
 * Ramps the active music track gain over a duration in milliseconds.
 * @param gain Target linear gain from 0.0 to 1.0.
 * @param milliseconds Fade duration in milliseconds.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
int S_MusicFade(float gain, uint32_t milliseconds);

/**
 * Sets one player listener position and forward direction for spatial panning.
 * @param player Zero-based player index.
 * @param position World-space listener XYZ position.
 * @param forward Unit-length world-space forward direction.
 */
void S_ListenerSet(int player, const float position[3], const float forward[3]);

#ifdef __cplusplus
}
#endif

#endif
