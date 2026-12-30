/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The MoTech audio output backend over the SDL device: it lists the playback devices, reopens the stream while
 * the game runs and mutes it. The mixer behind the pull function is never touched.
 */
#ifndef S_OUTPUT_H
#define S_OUTPUT_H

#include <stdint.h>

#include "audio/s_out_sdl.h"
#include "motech/audio_options.h"

/** The key of the device that follows the system default. */
#define S_OUTPUT_DEFAULT_DEVICE "auto"

/**
 * The backend.
 * @behavior Owns the open stream and answers MoTechAudioOutputApi.
 * @invariant A refused apply leaves the previous stream playing with its mute.
 */
typedef struct S_Output S_Output;

/**
 * Opens the default device in its own layout, without spatial audio, in the balanced buffer.
 * @param out Receives the backend, null on failure.
 * @param sample_rate The stream rate in Hz.
 * @param pull The pull function.
 * @param context The pull context.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOMEM or the status of the refused open.
 */
[[nodiscard]] int S_OutputOpen(S_Output **out, uint32_t sample_rate, S_OutPullFn pull, void *context);

/**
 * Closes the stream and frees the backend.
 * @param output The backend, may be null.
 */
void S_OutputClose(S_Output *output);

/**
 * Hands the clock of the mix to a host that pulls it itself.
 * @behavior Stops the open stream and leaves every later one stopped, so no device thread pulls again.
 * @invariant On MOTECH_OK the pull function runs no more. The mixer behind it takes one mixing thread.
 * @param output The backend.
 * @return MOTECH_OK, MOTECH_ERR_INVALID without a backend or the status of the refused stop.
 */
[[nodiscard]] int S_OutputHostClock(S_Output *output);

/**
 * Takes the first failure of the stream since the last call, see S_OutSdlStatus.
 * @param output The backend.
 * @return MOTECH_OK, the status of the failure, or MOTECH_ERR_INVALID when no stream is open.
 */
int S_OutputStatus(S_Output *output);

/**
 * Gives the table the audio options drive.
 * @param output The backend.
 * @return The table, valid as long as the backend, or null without one.
 */
const MoTechAudioOutputApi *S_OutputApi(const S_Output *output);

/**
 * Tells how the stream is open.
 * @param output The backend.
 * @return The config in force. Its device key points into the backend.
 */
MoTechAudioOutputConfig S_OutputConfig(const S_Output *output);

/**
 * Gives the speaker layouts a device of a channel count renders.
 * @param channels The channels the system reports for the device.
 * @return Bit 1u << layout for every MoTechSpeakerLayout.
 */
uint32_t S_OutputLayouts(int channels);

/**
 * Gives the buffer of a latency mode.
 * @param latency The MoTechAudioLatency.
 * @return The buffer in sample frames, 0 for an unknown mode.
 */
int S_OutputFrames(uint32_t latency);

#endif
