/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_out_sdl.h"

#include <SDL3/SDL.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

#include "motech/status.h"

constexpr size_t BLOCK_FRAMES = 512;
constexpr size_t FRAME_BYTES = 2 * sizeof(int16_t);

struct S_OutSdl {
    SDL_AudioStream *stream;
    S_OutPullFn pull;
    void *context;
    _Atomic int status;
};

static char last_error[256];

/**
 * Records the SDL error text for S_OutSdlError.
 *
 * @param what The step that failed.
 */
static void note_error(const char *what)
{
    (void)snprintf(last_error, sizeof last_error, "%s: %s", what, SDL_GetError());
}

/**
 * The SDL pull callback: asks the mixer for the frames the device wants and queues them.
 *
 * @param userdata The S_OutSdl.
 * @param stream The SDL stream.
 * @param additional The bytes the device wants now.
 * @param total The bytes the device wants in all.
 */
static void SDLCALL pull_audio(void *userdata, SDL_AudioStream *stream, int additional, int total)
{
    (void)total;
    S_OutSdl *device = userdata;
    if (additional <= 0 || atomic_load_explicit(&device->status, memory_order_acquire) != MOTECH_OK)
        return;
    int16_t block[BLOCK_FRAMES * 2];
    size_t frames = ((size_t)additional + FRAME_BYTES - 1) / FRAME_BYTES;
    while (frames) {
        const size_t count = frames < BLOCK_FRAMES ? frames : BLOCK_FRAMES;
        const int rc = device->pull(device->context, block, count);
        if (rc != (int)count) {
            atomic_store_explicit(&device->status, rc < 0 ? rc : MOTECH_ERR_IO, memory_order_release);
            return;
        }
        if (!SDL_PutAudioStreamData(stream, block, (int)(count * FRAME_BYTES))) {
            atomic_store_explicit(&device->status, MOTECH_ERR_IO, memory_order_release);
            return;
        }
        frames -= count;
    }
}

/**
 * Opens the default playback device and starts it.
 *
 * @param out Receives the device.
 * @param sample_rate The stream rate in Hz.
 * @param pull The pull function.
 * @param context The pull context.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_IO.
 */
int S_OutSdlOpen(S_OutSdl **out, uint32_t sample_rate, S_OutPullFn pull, void *context)
{
    if (!out)
        return MOTECH_ERR_INVALID;
    *out = nullptr;
    last_error[0] = '\0';
    if (!pull || sample_rate == 0)
        return MOTECH_ERR_INVALID;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        note_error("SDL_InitSubSystem(audio)");
        return MOTECH_ERR_IO;
    }
    S_OutSdl *device = calloc(1, sizeof *device);
    if (!device) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return MOTECH_ERR_NOMEM;
    }
    device->pull = pull;
    device->context = context;
    atomic_init(&device->status, MOTECH_OK);
    const SDL_AudioSpec spec = {.format = SDL_AUDIO_S16, .channels = 2, .freq = (int)sample_rate};
    device->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, pull_audio, device);
    if (!device->stream) {
        note_error("SDL_OpenAudioDeviceStream");
        free(device);
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return MOTECH_ERR_IO;
    }
    if (!SDL_ResumeAudioStreamDevice(device->stream)) {
        note_error("SDL_ResumeAudioStreamDevice");
        SDL_DestroyAudioStream(device->stream);
        free(device);
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return MOTECH_ERR_IO;
    }
    *out = device;
    return MOTECH_OK;
}

/**
 * Closes the device.
 *
 * @param device The device, may be null.
 */
void S_OutSdlClose(S_OutSdl *device)
{
    if (!device)
        return;
    SDL_DestroyAudioStream(device->stream);
    free(device);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

/**
 * Reports the last pull result.
 *
 * @param device The device.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_OutSdlStatus(const S_OutSdl *device)
{
    return device ? atomic_load_explicit(&device->status, memory_order_acquire) : MOTECH_ERR_INVALID;
}

/**
 * Names the last open failure.
 *
 * @return The message.
 */
const char *S_OutSdlError(void)
{
    return last_error;
}
