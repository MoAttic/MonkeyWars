/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Native game audio event and music track API over the audio plugin and S_MusicPlay.
 */
#ifndef S_EVENTS_H
#define S_EVENTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "audio/s_cues.h"
#include "motech/audio.h"
#include "motech/audio_spatial.h"
#include "motech/engine.h"
#include "motech/rng.h"
#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The player of a positioned sound that every seat hears: the listener nearest to the sound takes it. */
constexpr int S_EVENT_NEAREST = -1;
/** How far a positioned sound carries with the steep falloff. */
constexpr float S_EVENT_RANGE = 3072.0f;
/** The voices each seat brings to the mix, so the voice count grows with the fighters. */
constexpr size_t S_VOICES_PER_SEAT = 8;

/**
 * Tells how many voices the mixer and the event layer hold for a number of seats.
 * @param seats The seats, 1 or more.
 * @return S_VOICES_PER_SEAT for each seat, and never less than the MOTECH_AUDIO_MAX_VOICES of MoTech.
 */
static inline size_t S_EventsVoices(int seats)
{
    const size_t voices = (size_t)seats * S_VOICES_PER_SEAT;
    return voices > MOTECH_AUDIO_MAX_VOICES ? voices : MOTECH_AUDIO_MAX_VOICES;
}

/**
 * Spatial and gain parameters for one audio event voice. gain is a volume control: like every volume of the cartridge it
 * is squared on its way to the speaker, so half is a quarter as strong. pitch multiplies the pitch of the cue.
 */
typedef struct S_EventSource {
    float position[3];
    float gain;
    float pitch;
    int player; /* the listener of a spatial sound, a seat S_EventsAttach made room for or S_EVENT_NEAREST */
    bool spatial;
    bool ui; /* a menu cue: MOTECH_AUDIO_UI, heard while the gameplay sounds are held */
    intptr_t emitter; /* who makes the sound, 0 for no one named, see S_Emitter */
    intptr_t body; /* the player body whose weapon or voice makes a spatial sound, 0 for a sound of the world. A listener in
                      that body hears it dead ahead with no distance fade, see S_ListenerBody. */
} S_EventSource;

/**
 * Names the additive packs whose cue tables S_PackCue serves and whose songs S_PackTrack serves, in the order that numbers
 * their rows and songs. The input is copied
 * and stays until the next call, so it survives S_EventsDetach. The tables load on the first use.
 * @param packs The packs, may be null when count is 0.
 * @param count How many, 0 to forget them.
 */
void S_EventsPacks(const S_PackSource *packs, size_t count);

/**
 * Reads every sound the cue tables name and every music bank they play into memory, so a first play during a match reads
 * nothing. A level load calls it. What is already there is not read again.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT without a host, or the first failing status, each failure with a host log line.
 */
int S_EventsPreload(void);

/**
 * Picks a row of one cue of a pack owner by the pick rule of the cue.
 * @param pack The pack id.
 * @param kind The owner kind.
 * @param owner The owner id.
 * @param cue The cue name.
 * @return The number to give S_EventPlay. 0 when the owner lists the cue as missing, and, with a host log line, when
 * there is no such owner or cue or the tables did not load.
 */
uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue);

/**
 * Tells how often a pack character says the lines of a spoken cue.
 * @param pack The pack id.
 * @param owner The character id.
 * @param cue The cue, quip or enemy_spot.
 * @param out Receives the chance and the cooldown.
 * @return False for a character without a line for the cue, and then out is left alone.
 */
bool S_PackQuipOf(const char *pack, const char *owner, const char *cue, S_PackQuip *out);

/**
 * Picks one music track of a pack arena.
 * @param pack The pack id.
 * @param arena The arena id.
 * @param draw A random number of the caller. Equal draws pick the same track.
 * @return The number to give S_MusicTrack, 0 when the arena brings no music.
 */
uint32_t S_PackTrack(const char *pack, const char *arena, uint32_t draw);

/**
 * Starts one sound cue, of data/audio/cues.json or, from S_CUE_PACK_FIRST up, of a pack.
 * @param cue Numeric cue identifier.
 * @param source Gain, pitch, player, and spatial coordinates.
 * @param voice Optional destination receiving the allocated voice handle, 0 when nothing starts.
 * @return MOTECH_OK, also when nothing starts: the pack has no row for an id S_CuesAbsent names, or every voice is in
 * use and outranks the cue, as S_MixerStart ranks them,
 * MOTECH_ERR_NOT_FOUND for any other unknown cue, or MOTECH_ERR_INVALID.
 */
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice);

/**
 * Stops a playing event voice. It falls to silence over the release time of its cue, so the tail of a gun's loop is heard
 * after the trigger is let go. The handle is free at once.
 * @param voice Voice handle returned by S_EventPlay.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND, or MOTECH_ERR_FULL when the command ring has no room. The stop stays due then
 * and S_EventsUpdate posts it, so no loop is left playing.
 */
int S_EventStop(uint32_t voice);

/**
 * Queries whether an event voice is active.
 * @param voice Voice handle returned by S_EventPlay.
 * @return Non-zero while active, 0 when stopped or unknown.
 */
int S_EventState(uint32_t voice);

/**
 * Updates spatial position, gain, or pitch on an active voice. The voice keeps the source, and only what changed is
 * posted to the mixer.
 * @param voice Voice handle returned by S_EventPlay.
 * @param source Updated source parameters.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND, MOTECH_ERR_INVALID, MOTECH_ERR_CONTRACT for a positioned sound with no
 * listener set, or MOTECH_ERR_FULL.
 */
int S_EventSet(uint32_t voice, const S_EventSource *source);

/**
 * Places every live positioned voice again from where its source and the listeners are now. The host calls it once a
 * tick, after the cameras set the listeners. A voice whose gain and pan stay the same posts nothing. It also posts the
 * stops and the music change that the full command ring refused.
 */
void S_EventsUpdate(void);

/**
 * Plays a numbered music track, of data/audio/cues.json or, from S_CUE_PACK_FIRST up, of a pack. Another one still playing
 * fades out first, over its own fade time. A track that still plays is not started again, it only takes the new
 * gain. One that ended, or that a gain of 0 silenced, starts again at its first note.
 * @param track Numeric music track identifier.
 * @param gain Linear gain from 0.0 to 1.0, multiplied into the track gain.
 * @param loop True to loop playback continuously. The track loops when this or its loop field is true.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND, or MOTECH_ERR_FULL when the mixer has no room for a change. The change stays
 * due then and S_EventsUpdate makes it, unless another one is asked for first.
 */
int S_MusicTrack(uint32_t track, float gain, bool loop);

/**
 * Ends the numbered track in force: it fades out over its own fade time and the next S_MusicTrack starts afresh. Does
 * nothing when no numbered track is in force.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT from the fade, or MOTECH_ERR_FULL when S_EventsUpdate makes the fade later.
 */
int S_MusicEnd(void);

/**
 * Tells whether the numbered track in force played to its end by itself. Silence, a track that waits for room, for the fade
 * of another or for an audio device, and one that was ended or stopped are not over.
 * @return True once the track in force is over.
 */
bool S_MusicOver(void);

/**
 * Tells the event layer that the song in force is no numbered track. S_MusicPlay and S_MusicStop call it.
 * @param stop_due True when the full command ring refused the stop of that song. S_EventsUpdate stops it then, unless a track
 * is asked for first, whose start ends it.
 */
void S_EventsTrackLost(bool stop_due);

/**
 * Sets how much of every sound effect goes to the effect bus, the echo of a room or of water. Music is not touched.
 * @param mix 0.0 for none to 1.0 for all.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_FULL or MOTECH_ERR_CONTRACT while the plugin is closed.
 */
int S_EffectMix(float mix);

/**
 * Holds or releases the effects and voice lines. Music and menu cues play on.
 * @param held True to hold.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT with no audio device, or a negative MoTechStatus.
 */
int S_GameplayHold(bool held);

/**
 * Ramps the active music track gain over a duration in milliseconds. At 0 the song is over, and a later fade up does not
 * bring it back.
 * @param gain Target linear gain from 0.0 to 1.0.
 * @param milliseconds Fade duration in milliseconds.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND when no song is left to fade, MOTECH_ERR_FULL or
 * MOTECH_ERR_CONTRACT while the plugin is closed.
 */
int S_MusicFade(float gain, uint32_t milliseconds);

/**
 * Ramps the gain of the music as a whole, on top of every song and fade. It stays until the next call, and at 0 the song
 * plays on unheard and keeps its place.
 * @param gain Target linear gain from 0.0 to 1.0.
 * @param milliseconds Ramp duration in milliseconds.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_FULL or MOTECH_ERR_CONTRACT while the plugin is closed.
 */
int S_MusicGain(float gain, uint32_t milliseconds);

/**
 * Sets one player listener position and forward direction for spatial panning. Listeners and sources share the game world,
 * and a sound pans to the side of the picture it is seen on.
 * @param player Zero-based player index.
 * @param position World-space listener XYZ position.
 * @param forward World-space forward direction. Only its heading is kept, and one with no heading is refused with a host
 * log line.
 */
void S_ListenerSet(int player, const float position[3], const float forward[3]);

/**
 * Names the player body a seat listens from. A sound of that body's own weapon or voice is then heard by the seat as its own:
 * centered and unfaded, however the body moves and turns.
 * @param player Zero-based player index.
 * @param body The body, as S_EventSource.body names it, 0 for none.
 */
void S_ListenerBody(int player, intptr_t body);

/**
 * Drops the listener and the body of every player. A match calls it before it seats its players, so no seat of the match
 * before it still hears. Until S_ListenerSet names a listener again, a positioned sound is refused with MOTECH_ERR_CONTRACT.
 */
void S_ListenersClear(void);

/**
 * Gives the event layer the host that serves data/audio/cues.json, and room for the seats that listen. S_Open calls it.
 * The table loads on the first event call and a missing file fails that call with MOTECH_ERR_NOT_FOUND and a host log line.
 * @param host The engine host table, kept by pointer.
 * @param seats How many seats may listen, 1 or more. The listeners of an attach before are dropped.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no seats or MOTECH_ERR_NOMEM. A failure leaves no seat to listen.
 */
[[nodiscard]] int S_EventsAttach(const MoTechHost *host, int seats);

/**
 * Drops the host, the loaded table, the voice records and every listener. S_Close calls it.
 */
void S_EventsDetach(void);

/**
 * Invalidates the cached cue tables so data/audio/cues.json and the pack tables reload from the live VFS
 * on the next sound or music call (zero restart hot-swap).
 */
void S_EventsReload(void);

/**
 * Places a sound for the nearest of some listeners through the MoTech spatial contract, with the fade of its cue. The
 * coordinates are those of MoTech, whose right side is forward cross up. The game world is that world mirrored in X.
 * @param listeners The listeners, each with a level forward and +Y up.
 * @param count How many, above 0.
 * @param position Source position.
 * @param volume The volume control of the sound before the fade.
 * @param falloff The falloff of the cue.
 * @param gain Receives the gain of the louder channel: the volume times the fade, squared as every volume of the
 * cartridge is, times the share of that channel. S_FALLOFF_SILENT and any unknown kind give 0.
 * @param pan Receives the mixer pan from -1 left to 1 right.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID as motech_spatial_place refuses, with gain and pan unchanged.
 */
[[nodiscard]] int S_EventPlace(const MoTechSpatialListener *listeners, size_t count, const float position[3],
                               float volume, S_CueFalloff falloff, float *gain, float *pan);

/**
 * Draws the pitch of one start of a cue: its cents plus the base of its swing plus a random part of its reach, never over
 * 1200 and never under -6000, as the cartridge draws it.
 * @param cue The cue.
 * @param rng The generator, advanced three draws.
 * @return The pitch in cents.
 */
float S_EventCents(const S_Cue *cue, MoTechRng *rng);

#ifdef __cplusplus
}
#endif

#endif
