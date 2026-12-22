/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Native game audio event and music track API over S_AudioApi and S_MusicPlay.
 */
#ifndef S_EVENTS_H
#define S_EVENTS_H

#include <stdbool.h>
#include <stdint.h>

#include "motech/engine.h"
#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

constexpr int S_EVENT_PLAYERS = 8;
constexpr float S_EVENT_RANGE = 2000.0f;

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
 * Starts the cue an animation event names. The caller passes the cue and gain of one Pack_AnimEvent when the
 * clip reaches its frame, so weapon cues come from the model and not from code.
 * @param cue Pack_AnimEvent cue.
 * @param event_gain Pack_AnimEvent gain, multiplied into the cue gain.
 * @param source Gain, pitch, player, and spatial coordinates.
 * @param voice Optional destination receiving the allocated voice handle.
 * @return Same codes as S_EventPlay.
 */
int S_EventAnim(uint32_t cue, float event_gain, const S_EventSource *source, uint32_t *voice);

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
 * @param gain Linear gain from 0.0 to 1.0, multiplied into the track gain.
 * @param loop True to loop playback continuously. The track loops when this or its loop field is true.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
int S_MusicTrack(uint32_t track, float gain, bool loop);

/**
 * Ramps the active music track gain over a duration in milliseconds.
 * @param gain Target linear gain from 0.0 to 1.0.
 * @param milliseconds Fade duration in milliseconds.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_FULL or MOTECH_ERR_CONTRACT while the plugin is closed.
 */
int S_MusicFade(float gain, uint32_t milliseconds);

/**
 * Sets one player listener position and forward direction for spatial panning.
 * @param player Zero-based player index.
 * @param position World-space listener XYZ position.
 * @param forward Unit-length world-space forward direction.
 */
void S_ListenerSet(int player, const float position[3], const float forward[3]);

/**
 * Gives the event layer the host that serves data/audio/cues.json. S_Open calls it. The table loads on the
 * first event call and a missing file fails that call with MOTECH_ERR_NOT_FOUND and a host log line.
 * @param host The engine host table, kept by pointer.
 */
void S_EventsAttach(const MoTechHost *host);

/**
 * Drops the host, the loaded table, the voice records and every listener. S_Close calls it.
 */
void S_EventsDetach(void);

/**
 * Invalidates the cached cue table so data/audio/cues.json reloads immediately from the live VFS
 * on the next sound or music call (zero restart hot-swap).
 */
void S_EventsReload(void);

/**
 * Computes the stereo pan of a source for a listener. The right axis is forward turned a quarter turn about +Y.
 * @param listener Listener position.
 * @param forward Listener forward direction.
 * @param position Source position.
 * @return Pan from -1 left to 1 right, 0 for a source on the listener.
 */
float S_EventPan(const float listener[3], const float forward[3], const float position[3]);

/**
 * Computes the distance falloff gain, 1 at the listener and 0 at S_EVENT_RANGE or further.
 * @param distance Distance from the listener.
 * @return Linear factor from 0 to 1.
 */
float S_EventFalloff(float distance);

#ifdef __cplusplus
}
#endif

#endif
