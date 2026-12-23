/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The MonkeyWars pull mixer: PCM voices and the MIDI player mixed into 16 bit stereo, fed by a command ring.
 */
#ifndef S_MIXER_H
#define S_MIXER_H

#include <stddef.h>
#include <stdint.h>

#include "audio/s_midi.h"
#include "motech/audio.h"
#include "motech/cvar.h"

/** The default of the archived master volume cvar s_volume, as the cvar text. */
#define S_MIXER_DEFAULT_VOLUME "0.8"
/** The default of the archived music volume cvar s_musicvolume, as the cvar text. */
#define S_MIXER_DEFAULT_MUSIC_VOLUME "0.5"

/**
 * The mixer.
 * @behavior Answers play, stop and gain calls at once from shared voice slots and applies the data on the audio side
 * through the S_CommandRing at the start of each mix.
 * @invariant The producer calls play, stop, gain and music from one thread, and one other thread calls S_MixerMix.
 */
typedef struct S_Mixer S_Mixer;

/**
 * Creates a mixer.
 * @param sample_rate The output rate in Hz, 8000 to 192000.
 * @param volume The live s_volume cvar, never null.
 * @param music_volume The live s_musicvolume cvar, never null.
 * @return The mixer, or null on bad input or no memory.
 */
[[nodiscard]] S_Mixer *S_MixerCreate(uint32_t sample_rate, const MoTechCvar *volume, const MoTechCvar *music_volume);

/**
 * Destroys a mixer and every pending song.
 * @param mixer The mixer, may be null.
 */
void S_MixerDestroy(S_Mixer *mixer);

/**
 * Starts a voice.
 * @param mixer The mixer.
 * @param desc The voice description, its pcm is borrowed and must outlive the voice.
 * @return A positive voice id, MOTECH_ERR_INVALID or MOTECH_ERR_FULL.
 */
int S_MixerPlay(S_Mixer *mixer, const MoTechPlayDesc *desc);

/**
 * Stops a voice.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND for a stale id.
 */
int S_MixerStop(S_Mixer *mixer, int voice);

/**
 * Sets the gain of a voice.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param gain The linear gain, 0 to 1.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int S_MixerSetGain(S_Mixer *mixer, int voice, float gain);

/**
 * Sets the pan of a voice.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param pan Pan from -1 left to 1 right.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int S_MixerSetPan(S_Mixer *mixer, int voice, float pan);

/**
 * Sets the playback rate of a voice.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param pitch Rate multiplier above 0, 1 is the recorded pitch.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int S_MixerSetPitch(S_Mixer *mixer, int voice, float pitch);

/**
 * Tells whether a voice id is live.
 * @param mixer The mixer.
 * @param voice The voice id.
 * @return True while the voice plays.
 */
bool S_MixerVoiceActive(const S_Mixer *mixer, int voice);

/**
 * Ramps the song gain.
 * @param mixer The mixer.
 * @param gain Target linear gain, 0 to 1.
 * @param milliseconds Ramp time, 0 for at once.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_FULL when the ring is full.
 */
int S_MixerMusicFade(S_Mixer *mixer, float gain, uint32_t milliseconds);

/**
 * Starts a song. The mixer takes the song and frees it when it is replaced or stopped.
 * @param mixer The mixer.
 * @param song The parsed song.
 * @param gain The linear gain, 0 to 1.
 * @param loop True to loop.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT when the song has no instrument bank, or MOTECH_ERR_FULL when the ring is
 * full. On a failure the caller keeps the song.
 */
int S_MixerMusicPlay(S_Mixer *mixer, S_MidiSong *song, float gain, bool loop);

/**
 * Stops the song.
 * @param mixer The mixer.
 * @return MOTECH_OK or MOTECH_ERR_FULL when the ring is full.
 */
int S_MixerMusicStop(S_Mixer *mixer);

/**
 * Mixes interleaved stereo frames. Applies every posted command first, then mixes voices and music.
 * @param mixer The mixer.
 * @param out Receives 2 * frames samples.
 * @param frames The frame count.
 * @return The frame count or a negative MoTechStatus.
 */
int S_MixerMix(S_Mixer *mixer, int16_t *out, size_t frames);

/**
 * Counts the voices that still play.
 * @param mixer The mixer.
 * @return The number of live voice slots.
 */
size_t S_MixerActiveVoices(const S_Mixer *mixer);

/**
 * Tells whether a song is playing or fading.
 * @param mixer The mixer.
 * @return True while music is audible. Valid on the audio side.
 */
bool S_MixerMusicActive(const S_Mixer *mixer);

#endif
