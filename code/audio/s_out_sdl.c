/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_out_sdl.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"

constexpr size_t BLOCK_FRAMES = 512;
constexpr size_t MAX_CHANNELS = 8;
constexpr size_t RESAMPLER_AHEAD = 8;       /* SDL's resampler reads up to seven frames past the ones it asks for, plus rounding */
constexpr int CROSSFEED_ROOM = 64;          /* the most samples the far ear's delay takes, enough for 192000 Hz */
constexpr uint32_t CROSSFEED_PER_SECOND = 3000; /* the head's path to the far ear lasts 1/3000 second */
constexpr float CROSSFEED_KEEP = 0.65f;     /* what the far ear's low pass keeps of itself each 48000 Hz sample */

struct S_OutSdl {
    SDL_AudioStream *stream;
    S_OutPullFn pull;
    void *context;
    _Atomic int status;
    bool spatial;
    int src_channels;  /* channels of the stream the callback feeds: 2, or the device's for surround */
    int device_channels;
    int native_channels;
    int16_t delay[2][CROSSFEED_ROOM]; /* the crossfeed's delay lines, left then right */
    int delay_frames;  /* how much of the delay lines the stream's rate uses */
    float low_step;    /* how far the crossfeed's low pass moves each sample */
    int delay_at;
    float low[2];      /* the crossfeed's low pass state */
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
 * Clamps a float to a 16 bit sample.
 *
 * @param value The sample.
 * @return The clamped sample.
 */
static int16_t clamp16(float value)
{
    if (value > 32767.0f)
        return INT16_MAX;
    const float held = value < -32768.0f ? -32768.0f : value;
    return (int16_t)held;
}

/**
 * Mixes the far channel into each ear after a short delay and a low pass, the crossfeed that stands in for an HRTF on
 * headphones. The mixer's stereo frames are changed in place.
 *
 * @param device The device holding the delay lines.
 * @param block Interleaved stereo frames.
 * @param frames The frame count.
 */
static void crossfeed(S_OutSdl *device, int16_t *block, size_t frames)
{
    for (size_t i = 0; i < frames; ++i) {
        const int slot = device->delay_at;
        const float far_left = device->delay[0][slot];
        const float far_right = device->delay[1][slot];
        device->delay[0][slot] = block[2 * i];
        device->delay[1][slot] = block[2 * i + 1];
        device->delay_at = (slot + 1) % device->delay_frames;
        device->low[0] += device->low_step * (far_right - device->low[0]);
        device->low[1] += device->low_step * (far_left - device->low[1]);
        const float left = (float)block[2 * i] * 0.78f + device->low[0] * 0.30f;
        const float right = (float)block[2 * i + 1] * 0.78f + device->low[1] * 0.30f;
        block[2 * i] = clamp16(left);
        block[2 * i + 1] = clamp16(right);
    }
}

/**
 * Spreads stereo frames over a 5.1 or 7.1 layout in SDL channel order: front left and right, centre, no bass, rear
 * pair and for 7.1 the side pair.
 *
 * @param stereo Interleaved stereo frames.
 * @param frames The frame count.
 * @param channels 6 or 8.
 * @param out Receives frames * channels samples.
 */
static void surround(const int16_t *stereo, size_t frames, int channels, int16_t *out)
{
    for (size_t i = 0; i < frames; ++i) {
        const float left = stereo[2 * i], right = stereo[2 * i + 1];
        int16_t *frame = out + i * (size_t)channels;
        frame[0] = stereo[2 * i];
        frame[1] = stereo[2 * i + 1];
        frame[2] = clamp16((left + right) * 0.35f);
        frame[3] = 0;
        const float rear = channels == 8 ? 0.35f : 0.5f;
        frame[4] = clamp16(left * rear);
        frame[5] = clamp16(right * rear);
        if (channels == 8) {
            frame[6] = clamp16(left * 0.5f);
            frame[7] = clamp16(right * 0.5f);
        }
    }
}

/**
 * The SDL pull callback: asks the mixer for the frames the device wants, shapes them for the spatial mode and queues them.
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
    int16_t stereo[BLOCK_FRAMES * 2];
    int16_t wide[BLOCK_FRAMES * MAX_CHANNELS];
    const size_t frame_bytes = (size_t)device->src_channels * sizeof(int16_t);
    size_t frames = ((size_t)additional + frame_bytes - 1) / frame_bytes + RESAMPLER_AHEAD;
    while (frames) {
        const size_t count = frames < BLOCK_FRAMES ? frames : BLOCK_FRAMES;
        const int rc = device->pull(device->context, stereo, count);
        if (rc != (int)count) {
            atomic_store_explicit(&device->status, rc < 0 ? rc : MOTECH_ERR_IO, memory_order_release);
            return;
        }
        const void *data = stereo;
        if (device->src_channels != 2) {
            surround(stereo, count, device->src_channels, wide);
            data = wide;
        } else if (device->spatial) {
            crossfeed(device, stereo, count);
        }
        if (!SDL_PutAudioStreamData(stream, data, (int)(count * frame_bytes))) {
            atomic_store_explicit(&device->status, MOTECH_ERR_IO, memory_order_release);
            return;
        }
        frames -= count;
    }
}

/**
 * Finds a playback device by its name.
 *
 * @param name The device name, or auto for the default device.
 * @return The device id, or 0 when no device has the name.
 */
static SDL_AudioDeviceID find_device(const char *name)
{
    if (!name || !strcmp(name, "auto"))
        return SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    int count = 0;
    SDL_AudioDeviceID *devices = SDL_GetAudioPlaybackDevices(&count);
    SDL_AudioDeviceID found = 0;
    for (int i = 0; devices && i < count && !found; ++i) {
        const char *device_name = SDL_GetAudioDeviceName(devices[i]);
        if (device_name && !strcmp(device_name, name))
            found = devices[i];
    }
    SDL_free(devices);
    return found;
}

int S_OutSdlDevices(char names[][S_OUT_DEVICE_NAME], int capacity)
{
    int count = 0, written = 0;
    SDL_AudioDeviceID *devices = SDL_WasInit(SDL_INIT_AUDIO) ? SDL_GetAudioPlaybackDevices(&count) : nullptr;
    for (int i = 0; names && devices && i < count && written < capacity; ++i) {
        const char *name = SDL_GetAudioDeviceName(devices[i]);
        bool skip = !name || !name[0] || strlen(name) >= S_OUT_DEVICE_NAME || strchr(name, '"');
        for (int seen = 0; seen < written && !skip; ++seen)
            skip = !strcmp(names[seen], name);
        if (!skip)
            (void)snprintf(names[written++], S_OUT_DEVICE_NAME, "%s", name);
    }
    SDL_free(devices);
    return written;
}

/**
 * Tells whether a channel count is a layout a caller may ask for.
 *
 * @param channels The count.
 * @return True for 0, the device's own, and for mono, stereo, 5.1 and 7.1.
 */
static bool known_layout(int channels)
{
    return channels == 0 || channels == 1 || channels == 2 || channels == 6 || channels == (int)MAX_CHANNELS;
}

/**
 * Opens a playback device with a layout, spatial audio and a buffer and starts it. The mixer behind the pull function is
 * not touched, so a caller that reopens the device keeps its music, voices and volumes.
 *
 * @param out Receives the device.
 * @param sample_rate The stream rate in Hz.
 * @param config The device, layout, spatial audio and buffer.
 * @param pull The pull function.
 * @param context The pull context.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_UNSUPPORTED or MOTECH_ERR_IO.
 */
int S_OutSdlOpen(S_OutSdl **out, uint32_t sample_rate, const S_OutSdlConfig *config, S_OutPullFn pull, void *context)
{
    if (!out)
        return MOTECH_ERR_INVALID;
    *out = nullptr;
    last_error[0] = '\0';
    if (!pull || sample_rate == 0 || sample_rate > (uint32_t)INT32_MAX || !config || !config->device ||
        !known_layout(config->channels) || config->frames < 0)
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
    device->spatial = config->spatial;
    const uint32_t delay = sample_rate / CROSSFEED_PER_SECOND;
    int delay_frames = 1;
    if (delay >= 1)
        delay_frames = delay > (uint32_t)CROSSFEED_ROOM ? CROSSFEED_ROOM : (int)delay;
    device->delay_frames = delay_frames;
    device->low_step = 1.0f - powf(CROSSFEED_KEEP, 48000.0f / (float)sample_rate);
    atomic_init(&device->status, MOTECH_OK);
    int refusal = MOTECH_ERR_IO;
    const SDL_AudioDeviceID wanted = find_device(config->device);
    if (!wanted) {
        (void)snprintf(last_error, sizeof last_error, "no playback device is named %s", config->device);
        goto failed;
    }
    SDL_AudioSpec native;
    if (!SDL_GetAudioDeviceFormat(wanted, &native, nullptr)) {
        note_error("SDL_GetAudioDeviceFormat");
        goto failed;
    }
    device->native_channels = native.channels;
    char frames[16] = "";
    if (config->frames)
        (void)snprintf(frames, sizeof frames, "%d", config->frames);
    if (!SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, config->frames ? frames : nullptr)) {
        note_error("SDL_SetHint(sample frames)");
        goto failed;
    }
    const SDL_AudioSpec layout = {.format = SDL_AUDIO_S16, .channels = config->channels, .freq = (int)sample_rate};
    device->stream = SDL_OpenAudioDeviceStream(wanted, config->channels ? &layout : nullptr, nullptr, nullptr);
    if (!device->stream) {
        note_error("SDL_OpenAudioDeviceStream");
        goto failed;
    }
    const SDL_AudioDeviceID id = SDL_GetAudioStreamDevice(device->stream);
    SDL_AudioSpec actual;
    if (!SDL_GetAudioDeviceFormat(id, &actual, nullptr)) {
        note_error("SDL_GetAudioDeviceFormat");
        goto failed;
    }
    device->device_channels = actual.channels;
    if (actual.channels < config->channels) {
        (void)snprintf(last_error, sizeof last_error, "the device opened with %d channels, not the %d asked for",
                       actual.channels, config->channels);
        refusal = MOTECH_ERR_UNSUPPORTED;
        goto failed;
    }
    /* SDL never opens a device with fewer channels than its own, so a smaller layout plays on a wider device's first
     * speakers and the layout asked for decides what spatial audio does. */
    const int layout_in_force = config->channels ? config->channels : actual.channels;
    if (config->spatial && layout_in_force != 2 && layout_in_force != 6 && layout_in_force != 8) {
        (void)snprintf(last_error, sizeof last_error,
                       "spatial audio needs a stereo, 5.1 or 7.1 layout, this one has %d channels", layout_in_force);
        refusal = MOTECH_ERR_UNSUPPORTED;
        goto failed;
    }
    device->src_channels = config->spatial && layout_in_force > 2 ? layout_in_force : 2;
    const SDL_AudioSpec source = {.format = SDL_AUDIO_S16, .channels = device->src_channels, .freq = (int)sample_rate};
    if (!SDL_SetAudioStreamFormat(device->stream, &source, nullptr)) {
        note_error("SDL_SetAudioStreamFormat");
        goto failed;
    }
    if (!SDL_SetAudioStreamGetCallback(device->stream, pull_audio, device)) {
        note_error("SDL_SetAudioStreamGetCallback");
        goto failed;
    }
    if (!SDL_ResumeAudioStreamDevice(device->stream)) {
        note_error("SDL_ResumeAudioStreamDevice");
        goto failed;
    }
    *out = device;
    return MOTECH_OK;
failed:
    if (device->stream)
        SDL_DestroyAudioStream(device->stream);
    free(device);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return refusal;
}

int S_OutSdlNativeChannels(const S_OutSdl *device)
{
    return device ? device->native_channels : 0;
}

int S_OutSdlSetGain(S_OutSdl *device, float gain)
{
    if (!device)
        return MOTECH_ERR_INVALID;
    if (!SDL_SetAudioStreamGain(device->stream, gain)) {
        note_error("SDL_SetAudioStreamGain");
        return MOTECH_ERR_IO;
    }
    return MOTECH_OK;
}

float S_OutSdlGain(const S_OutSdl *device)
{
    return device ? SDL_GetAudioStreamGain(device->stream) : -1.0f;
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
 * Reports the channels the device opened with.
 *
 * @param device The device.
 * @return The channel count, 0 for no device.
 */
int S_OutSdlChannels(const S_OutSdl *device)
{
    return device ? device->device_channels : 0;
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
