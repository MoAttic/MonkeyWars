/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Audio plugin contract exposing the pull mixer and MIDI music sequencer behind MoTechAudioApi.
 */
#ifndef S_PLUGIN_H
#define S_PLUGIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "audio/s_mixer.h"
#include "motech/audio.h"
#include "motech/audio_options.h"
#include "motech/engine.h"
#include "motech/plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Builds the MoTech Audio plugin descriptor for the MonkeyWars pull mixer.
 * @return Plugin descriptor ready for motech_engine_register_plugin.
 */
MoTechPluginInfo S_Plugin(void);

/**
 * Opens the audio plugin on a host: registers the four archived volume cvars of MoTech and the commands
 * music, stopmusic and playsound, builds the mixer and starts the SDL playback device.
 * Call it once after the engine exists and before motech_engine_boot. There is no silent mode: a missing
 * device fails.
 * @param host The engine host table.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_EXISTS when already open, MOTECH_ERR_CONTRACT for an
 * incomplete host, MOTECH_ERR_NOMEM, or MOTECH_ERR_IO when the playback device cannot start.
 */
[[nodiscard]] int S_Open(const MoTechHost *host);

/**
 * Builds the audio options table over the open plugin and puts the saved values live. Call it once after config.cfg and
 * the run line ran.
 * @param cvars The registry of the host that opened the plugin.
 * @param focused Whether the window has the focus now.
 * @param refused Hears of a saved or typed value that could not go live.
 * @param user Context of refused.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT while the plugin is closed, MOTECH_ERR_EXISTS when the table is open, or the
 * status of motech_audio_options_create.
 */
[[nodiscard]] int S_OptionsOpen(MoTechCvarRegistry *cvars, bool focused, MoTechAudioRefusedFn refused, void *user);

/**
 * Gives the audio options table.
 * @return The table, or null while it is not open.
 */
MoTechAudioOptions *S_Options(void);

/**
 * Flushes the decoded sound cache so the next play reads from the mounted packs again. Voices that play keep their old
 * sound until they end.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT while closed, or MOTECH_ERR_NOMEM.
 */
[[nodiscard]] int S_CacheFlush(void);

/**
 * Reads and decodes a WAV into the cache ahead of its first play. A sound above the mixer rate of 22050 Hz is low pass
 * resampled to it.
 * @param wav_path Virtual pack path.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT while closed, or the statuses of a failed read or decode.
 */
[[nodiscard]] int S_CacheLoad(const char *wav_path);

/**
 * Loads a music bank with its samples ahead of the first song.
 * @param pack The id of an additive pack, or null for the bank of the cartridge.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT while closed, or the statuses of a failed load.
 */
[[nodiscard]] int S_MusicLoad(const char *pack);

/**
 * Closes the audio plugin: stops the device, then frees the mixer and every cached sound.
 * Every voice id is invalid afterwards.
 */
void S_Close(void);

/**
 * Plays a WAV from the mounted VFS as a voice. The decoded PCM is cached for the life of the plugin.
 * @param wav_path Virtual pack path such as audio/hit.wav.
 * @param audio_class MOTECH_AUDIO_SFX, or MOTECH_AUDIO_VOICE for a voice line.
 * @param gain Linear gain, 0 to 1.
 * @param pan Pan from -1 left to 1 right.
 * @param loop True to loop.
 * @return A positive voice id, or a negative MoTechStatus: MOTECH_ERR_NOT_FOUND for a missing file,
 * MOTECH_ERR_FORMAT for a bad WAV, MOTECH_ERR_FULL when no voice is free, MOTECH_ERR_INVALID for an
 * empty path or a refused voice description, or MOTECH_ERR_CONTRACT while closed.
 */
int S_PlayFile(const char *wav_path, uint32_t audio_class, float gain, float pan, bool loop);

/**
 * Plays a WAV from the pack as a cue of a table asks, see S_MixerStart.
 * @param wav_path Virtual pack path such as audio/hit.wav.
 * @param audio_class The MoTechAudioClass.
 * @param gain Linear gain, 0 to 1.
 * @param pan Pan from -1 left to 1 right.
 * @param loop True to loop.
 * @param start The loop, its points at the rate of the file, pitch, priority, release time and emitter.
 * @return The answers of S_PlayFile, and MOTECH_ERR_INVALID for a loop outside the sound or a pitch not above 0.
 */
int S_PlayCue(const char *wav_path, uint32_t audio_class, float gain, float pan, bool loop, const S_VoiceStart *start);

/**
 * Releases a live voice: it falls to silence over its release time.
 * @param voice Voice id.
 * @param release_us The release time in microseconds. A time under five milliseconds takes five, so no cut makes a click.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a stale id, or MOTECH_ERR_CONTRACT while closed.
 */
int S_VoiceStop(int voice, uint32_t release_us);

/**
 * Sets the gain of a live voice. A gain of 0 is reached over a short glide, so muting does not click.
 * @param voice Voice id.
 * @param gain Linear gain, 0 to 1.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND or MOTECH_ERR_CONTRACT while closed.
 */
int S_VoiceGain(int voice, float gain);

/**
 * Sets the pan of a live voice.
 * @param voice Voice id from S_PlayFile or the play_pcm table call.
 * @param pan Pan from -1 left to 1 right.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND or MOTECH_ERR_CONTRACT while closed.
 */
int S_VoicePan(int voice, float pan);

/**
 * Sets the playback rate of a live voice.
 * @param voice Voice id.
 * @param pitch Rate multiplier above 0.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND or MOTECH_ERR_CONTRACT while closed.
 */
int S_VoicePitch(int voice, float pitch);

/**
 * Tells whether a voice is still playing.
 * @param voice Voice id.
 * @return True while the voice plays, false for a finished, stopped or unknown id.
 */
bool S_VoiceActive(int voice);

/**
 * Starts streaming a MIDI music track from the mounted VFS.
 * @param midi_path Virtual pack path to the MIDI sequence file.
 * @param gain Linear playback gain multiplier.
 * @param loop True to loop seamlessly at track end.
 * @param fade_ms How long a song still playing fades out before this one starts, 0 for a few milliseconds.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int S_MusicPlay(const char *midi_path, float gain, bool loop, uint32_t fade_ms);

/**
 * Starts streaming a MIDI music track of an additive pack on the instruments of that pack: the bank data/<pack>/music.bin
 * with its samples audio/<pack>/music/<id>.wav, the id as eight hex digits. The bank is read once and kept until S_Close.
 * @param pack The pack id.
 * @param midi_path Virtual pack path to the MIDI sequence file.
 * @param gain Linear playback gain multiplier.
 * @param loop True to loop seamlessly at track end.
 * @param fade_ms How long a song still playing fades out before this one starts, 0 for a few milliseconds.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int S_PackMusicPlay(const char *pack, const char *midi_path, float gain, bool loop, uint32_t fade_ms);

/**
 * Stops the currently active MIDI music stream.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT while the plugin is closed, or MOTECH_ERR_FULL when the command ring has no room.
 * The stop stays due then and S_EventsUpdate posts it, so no song is left playing.
 */
int S_MusicStop(void);

/**
 * Tells whether the song asked for last still waits or plays.
 * @return False once it ended, was stopped or faded to silence, and while the plugin is closed.
 */
bool S_MusicLives(void);

/**
 * Hands the volume cvars to the audio side, frees the songs that are over and logs a song or a playback device that failed.
 * The game calls it once a tick, on the thread that sets the cvars and starts the songs, so the audio thread reads no cvar
 * and frees no song. A device that failed is tried again by its own callback.
 */
void S_Frame(void);

#ifdef __cplusplus
}
#endif

#endif
