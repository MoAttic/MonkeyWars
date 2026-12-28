/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_out_sdl.h"

#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/audio_spatial.h"
#include "motech/status.h"

constexpr size_t BLOCK_FRAMES = 512;
constexpr size_t MAX_CHANNELS = 8;
constexpr size_t RESAMPLER_AHEAD = 8;       /* SDL's resampler reads up to seven frames past the ones it asks for, plus rounding */
constexpr float FULL_SCALE_16 = 32768.0f;    /* the 16 bit value of 1.0 in the output stage */

struct S_OutSdl {
    SDL_AudioStream *stream;
    S_OutPullFn pull;
    void *context;
    _Atomic int status;
    MoTechSpatialOutput *stage; /* the output stage of spatial audio, null without it */
    int src_channels;  /* channels of the stream the callback feeds: 2, or those of the output stage */
    int device_channels;
    int native_channels;
};

static char last_error[256];

/**
 * Records a text for S_OutSdlError. A long one is cut.
 *
 * @param format A printf format.
 */
[[gnu::format(printf, 1, 2)]] static void note_text(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    if (vsnprintf(last_error, sizeof last_error, format, args) < 0)
        last_error[0] = '\0';
    va_end(args);
}

/**
 * Records the SDL error text for S_OutSdlError.
 *
 * @param what The step that failed.
 */
static void note_error(const char *what)
{
    note_text("%s: %s", what, SDL_GetError());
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
 * Runs mixer frames through the output stage, which works in floats.
 *
 * @param stage The output stage.
 * @param stereo Interleaved stereo frames.
 * @param frames The frame count, at most BLOCK_FRAMES.
 * @param out Receives frames times the channels of the stage samples.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int shape(MoTechSpatialOutput *stage, const int16_t *stereo, size_t frames, int16_t *out)
{
    float mix[BLOCK_FRAMES * 2];
    float shaped[BLOCK_FRAMES * MAX_CHANNELS];
    for (size_t i = 0; i < frames * 2; ++i)
        mix[i] = (float)stereo[i] / FULL_SCALE_16;
    const int rc = motech_spatial_output_apply(stage, mix, shaped, frames);
    if (rc < 0)
        return rc;
    const size_t samples = frames * motech_spatial_output_channels(stage);
    for (size_t i = 0; i < samples; ++i)
        out[i] = clamp16(shaped[i] * FULL_SCALE_16);
    return MOTECH_OK;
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
    int16_t shaped[BLOCK_FRAMES * MAX_CHANNELS];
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
        if (device->stage) {
            const int staged = shape(device->stage, stereo, count, shaped);
            if (staged != MOTECH_OK) {
                atomic_store_explicit(&device->status, staged, memory_order_release);
                return;
            }
            data = shaped;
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

/**
 * Tells whether a device name can stand in the settings.
 *
 * @param name The name, or null.
 * @return True for a name that fits and holds no quote.
 */
static bool name_usable(const char *name)
{
    if (!name || !name[0])
        return false;
    return strlen(name) < S_OUT_DEVICE_NAME && !strchr(name, '"');
}

int S_OutSdlDevices(char names[][S_OUT_DEVICE_NAME], int capacity)
{
    int count = 0, written = 0;
    SDL_AudioDeviceID *devices = SDL_WasInit(SDL_INIT_AUDIO) ? SDL_GetAudioPlaybackDevices(&count) : nullptr;
    const int listed = names && devices ? count : 0;
    for (int i = 0; i < listed && written < capacity; ++i) {
        const char *name = SDL_GetAudioDeviceName(devices[i]);
        bool skip = !name_usable(name);
        for (int seen = 0; seen < written && !skip; ++seen)
            skip = !strcmp(names[seen], name);
        if (!skip)
            memcpy(names[written++], name, strlen(name) + 1);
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
    const bool plain = channels == 0 || channels == 1 || channels == 2;
    return plain || channels == 6 || channels == (int)MAX_CHANNELS;
}

/**
 * Tells whether a config can be opened.
 *
 * @param config The config, or null.
 * @return True for a named device, a layout a caller may ask for and a buffer that is not negative.
 */
static bool config_valid(const S_OutSdlConfig *config)
{
    if (!config || !config->device)
        return false;
    return known_layout(config->channels) && config->frames >= 0;
}

/**
 * Opens the stream of a device with a layout and a buffer.
 *
 * @param device Receives the stream and the channels of the device.
 * @param sample_rate The stream rate in Hz.
 * @param config The device, layout and buffer.
 * @return MOTECH_OK, MOTECH_ERR_UNSUPPORTED or MOTECH_ERR_IO, with the reason noted.
 */
static int open_stream(S_OutSdl *device, uint32_t sample_rate, const S_OutSdlConfig *config)
{
    const SDL_AudioDeviceID wanted = find_device(config->device);
    if (!wanted) {
        note_text("no playback device is named %s", config->device);
        return MOTECH_ERR_IO;
    }
    SDL_AudioSpec native;
    if (!SDL_GetAudioDeviceFormat(wanted, &native, nullptr)) {
        note_error("SDL_GetAudioDeviceFormat");
        return MOTECH_ERR_IO;
    }
    device->native_channels = native.channels;
    char frames[16] = "";
    if (config->frames && snprintf(frames, sizeof frames, "%d", config->frames) < 0)
        frames[0] = '\0';
    if (!SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, config->frames ? frames : nullptr)) {
        note_error("SDL_SetHint(sample frames)");
        return MOTECH_ERR_IO;
    }
    const SDL_AudioSpec layout = {.format = SDL_AUDIO_S16, .channels = config->channels, .freq = (int)sample_rate};
    device->stream = SDL_OpenAudioDeviceStream(wanted, config->channels ? &layout : nullptr, nullptr, nullptr);
    if (!device->stream) {
        note_error("SDL_OpenAudioDeviceStream");
        return MOTECH_ERR_IO;
    }
    const SDL_AudioDeviceID id = SDL_GetAudioStreamDevice(device->stream);
    SDL_AudioSpec actual;
    if (!SDL_GetAudioDeviceFormat(id, &actual, nullptr)) {
        note_error("SDL_GetAudioDeviceFormat");
        return MOTECH_ERR_IO;
    }
    device->device_channels = actual.channels;
    if (actual.channels < config->channels) {
        note_text("the device opened with %d channels, not the %d asked for", actual.channels, config->channels);
        return MOTECH_ERR_UNSUPPORTED;
    }
    return MOTECH_OK;
}

/**
 * Makes the output stage of spatial audio.
 *
 * @param device The device, its stream open. Receives the stage.
 * @param sample_rate The stream rate in Hz.
 * @param channels The layout asked for, 0 for that of the device.
 * @return MOTECH_OK or a negative MoTechStatus, with the reason noted.
 */
static int open_stage(S_OutSdl *device, uint32_t sample_rate, int channels)
{
    /* SDL never opens a device with fewer channels than its own, so a smaller layout plays on a wider device's first
     * speakers and the layout asked for decides what spatial audio does. */
    const int layout_in_force = channels ? channels : device->device_channels;
    uint32_t speakers;
    switch (layout_in_force) {
    case 2: speakers = MOTECH_SPEAKERS_HEADPHONES; break;
    case 6: speakers = MOTECH_SPEAKERS_SURROUND51; break;
    case 8: speakers = MOTECH_SPEAKERS_SURROUND71; break;
    default:
        note_text("spatial audio needs a stereo, 5.1 or 7.1 layout, this one has %d channels", layout_in_force);
        return MOTECH_ERR_UNSUPPORTED;
    }
    const int staged = motech_spatial_output_create(speakers, sample_rate, &device->stage);
    if (staged != MOTECH_OK)
        note_text("motech_spatial_output_create: %s", motech_status_name(staged));
    return staged;
}

/**
 * Starts to feed an open stream.
 *
 * @param device The device, its stream open and its output stage made.
 * @param sample_rate The stream rate in Hz.
 * @return MOTECH_OK or MOTECH_ERR_IO, with the reason noted.
 */
static int start_stream(S_OutSdl *device, uint32_t sample_rate)
{
    device->src_channels = device->stage ? (int)motech_spatial_output_channels(device->stage) : 2;
    const SDL_AudioSpec source = {.format = SDL_AUDIO_S16, .channels = device->src_channels, .freq = (int)sample_rate};
    if (!SDL_SetAudioStreamFormat(device->stream, &source, nullptr)) {
        note_error("SDL_SetAudioStreamFormat");
        return MOTECH_ERR_IO;
    }
    if (!SDL_SetAudioStreamGetCallback(device->stream, pull_audio, device)) {
        note_error("SDL_SetAudioStreamGetCallback");
        return MOTECH_ERR_IO;
    }
    if (!SDL_ResumeAudioStreamDevice(device->stream)) {
        note_error("SDL_ResumeAudioStreamDevice");
        return MOTECH_ERR_IO;
    }
    return MOTECH_OK;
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
    const bool rated = sample_rate > 0 && sample_rate <= (uint32_t)INT32_MAX;
    if (!pull || !rated || !config_valid(config))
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
    int status = open_stream(device, sample_rate, config);
    if (status == MOTECH_OK && config->spatial)
        status = open_stage(device, sample_rate, config->channels);
    if (status == MOTECH_OK)
        status = start_stream(device, sample_rate);
    if (status == MOTECH_OK) {
        *out = device;
        return MOTECH_OK;
    }
    if (device->stream)
        SDL_DestroyAudioStream(device->stream);
    motech_spatial_output_destroy(device->stage);
    free(device);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return status;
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
    motech_spatial_output_destroy(device->stage);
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
