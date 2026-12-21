/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Audio plugin contract exposing the pull mixer and MIDI music sequencer behind MoTechAudioApi.
 */
#ifndef S_PLUGIN_H
#define S_PLUGIN_H

#include <stdbool.h>

#include "motech/audio.h"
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
 * Starts streaming a MIDI music track from the mounted VFS.
 * @param midi_path Virtual pack path to the MIDI sequence file.
 * @param gain Linear playback gain multiplier.
 * @param loop True to loop seamlessly at track end.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int S_MusicPlay(const char *midi_path, float gain, bool loop);

/**
 * Stops the currently active MIDI music stream.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int S_MusicStop(void);

#ifdef __cplusplus
}
#endif

#endif
