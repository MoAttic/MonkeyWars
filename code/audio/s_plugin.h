/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Audio plugin contract exposing the pull mixer and MIDI music sequencer behind MoTechAudioApi.
 */
#ifndef S_PLUGIN_H
#define S_PLUGIN_H

#include <stdbool.h>
#include <stddef.h>

#include "audio/s_out_sdl.h"
#include "motech/audio.h"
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
 * Returns the MoTech Audio API table.
 * @return Pointer to the static MoTechAudioApi table.
 */
const MoTechAudioApi *S_AudioApi(void);

/**
 * Opens the audio plugin on a host: registers the archived cvars s_volume and s_musicvolume and the commands
 * music, stopmusic and playsound, builds the mixer and starts the SDL playback device.
 * Call it once after the engine exists and before motech_engine_boot. There is no silent mode: a missing
 * device fails.
 * @param host The engine host table.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_EXISTS when already open, MOTECH_ERR_CONTRACT for an
 * incomplete host, or MOTECH_ERR_IO when the playback device cannot start.
 */
[[nodiscard]] int S_Open(const MoTechHost *host);

/**
 * Reconfigures the SDL3 playback stream live: the device, the speaker layout and the spatial mode. The mixer stays, so the
 * music, the voices and the volumes are intact. A refused open opens the previous stream again.
 * @param config The device name or auto, the layout (0, 1, 2, 6 or 8 channels) and the spatial mode.
 * @param error Receives the exact refusal.
 * @param capacity Size of the error buffer.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT when the plugin is closed, MOTECH_ERR_INVALID or the status of the refused open.
 */
[[nodiscard]] int S_OutputReconfigure(const S_OutSdlConfig *config, char *error, size_t capacity);

/**
 * Reads the playback stream settings in force.
 * @param config Receives the device name, layout and spatial mode. The name points into the plugin.
 * @return True when the plugin has a device.
 */
bool S_OutputGet(S_OutSdlConfig *config);

/**
 * Flushes the decoded sound cache so the next play reads from the mounted packs again. Voices that play keep their old
 * sound until they end.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT while closed, or MOTECH_ERR_FULL when too many sounds still wait to retire.
 */
[[nodiscard]] int S_CacheFlush(void);

/**
 * Closes the audio plugin: stops the device, then frees the mixer and every cached sound.
 * Every voice id is invalid afterwards.
 */
void S_Close(void);

/**
 * Plays a WAV from the mounted VFS as a sound effect voice. The decoded PCM is cached for the life of the plugin.
 * @param wav_path Virtual pack path such as audio/hit.wav.
 * @param gain Linear gain, 0 to 1.
 * @param pan Pan from -1 left to 1 right.
 * @param loop True to loop.
 * @return A positive voice id, or a negative MoTechStatus: MOTECH_ERR_NOT_FOUND for a missing file,
 * MOTECH_ERR_FORMAT for a bad WAV, MOTECH_ERR_FULL when no voice or cache slot is free.
 */
int S_PlayFile(const char *wav_path, float gain, float pan, bool loop);

/**
 * Plays a WAV from the mounted VFS as a voice whose loop repeats a part of the sound.
 * @param wav_path Virtual pack path such as audio/hit.wav.
 * @param gain Linear gain, 0 to 1.
 * @param pan Pan from -1 left to 1 right.
 * @param loop_start First frame of the loop.
 * @param loop_end Frame after the last one of the loop.
 * @return The answers of S_PlayFile, and MOTECH_ERR_INVALID for a loop outside the sound.
 */
int S_PlayFileLoop(const char *wav_path, float gain, float pan, uint32_t loop_start, uint32_t loop_end);

/**
 * Releases a live voice: it falls to silence over a few milliseconds, so the cut makes no click.
 * @param voice Voice id.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a stale id, or MOTECH_ERR_CONTRACT while closed.
 */
int S_VoiceStop(int voice);

/**
 * Sets the gain of a live voice.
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
 * @param fade_ms How long a song still playing fades out before this one starts, 0 to replace it at once.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int S_MusicPlay(const char *midi_path, float gain, bool loop, uint32_t fade_ms);

/**
 * Stops the currently active MIDI music stream.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int S_MusicStop(void);

#ifdef __cplusplus
}
#endif

#endif
