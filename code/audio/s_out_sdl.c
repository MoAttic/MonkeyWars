/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_out_sdl.h"

#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_sample.h"
#include "motech/audio_spatial.h"
#include "motech/status.h"

constexpr size_t BLOCK_FRAMES = 512;
constexpr size_t MAX_CHANNELS = 8;
constexpr size_t RESAMPLER_AHEAD = 8;       /* SDL's resampler reads up to seven frames past the ones it asks for, plus rounding */

struct S_OutSdl {
    SDL_AudioStream *stream;
    S_OutPullFn pull;
    void *context;
    _Atomic int status; /* the first failure of the callback not yet told, MOTECH_OK for none */
    MoTechSpatialOutput *stage; /* the output stage of spatial audio, null without it */
    S_FinalStage final;         /* the limiter and the conversion after it */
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
 * Joins the two buses in the channels of the stream. The crossfeed of headphones would narrow the stereo image of the music
 * and color it, so it shapes the game bus alone and the music joins after it. Surround speakers spread both.
 *
 * @param device The device.
 * @param buses The two buses. The game bus is overwritten.
 * @param shaped Room for the frames in the channels of the output stage.
 * @param frames The frame count.
 * @param mix Receives the whole mix, which is the game bus or shaped.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int join(S_OutSdl *device, const S_Buses *buses, float *shaped, size_t frames, float **mix)
{
    const bool headphones = device->stage && device->src_channels == 2;
    *mix = buses->game;
    if (!headphones)
        S_BusAdd(buses->game, buses->music, frames);
    if (!device->stage)
        return MOTECH_OK;
    const int staged = motech_spatial_output_apply(device->stage, buses->game, shaped, frames);
    if (staged < 0)
        return staged;
    *mix = shaped;
    if (headphones)
        S_BusAdd(shaped, buses->music, frames);
    return MOTECH_OK;
}

/**
 * Pulls one block of both buses, joins them for the spatial mode, limits the sum and queues it. The mix stays in floats up
 * to the limiter, so a crossfeed that adds up past full scale is turned down and not cut.
 *
 * @param device The device.
 * @param stream The SDL stream.
 * @param frames The frame count, at most BLOCK_FRAMES.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int feed(S_OutSdl *device, SDL_AudioStream *stream, size_t frames)
{
    float game[BLOCK_FRAMES * 2];
    float music[BLOCK_FRAMES * 2];
    float shaped[BLOCK_FRAMES * MAX_CHANNELS];
    int16_t samples[BLOCK_FRAMES * MAX_CHANNELS];
    const S_Buses buses = {.game = game, .music = music};
    const int pulled = device->pull(device->context, &buses, frames);
    if (pulled != (int)frames)
        return pulled < 0 ? pulled : MOTECH_ERR_IO;
    float *mix = nullptr;
    const int joined = join(device, &buses, shaped, frames, &mix);
    if (joined < 0)
        return joined;
    const int count = S_FinalStageRun(&device->final, mix, samples, frames);
    if (count < 0)
        return count;
    return SDL_PutAudioStreamData(stream, samples, count * (int)sizeof samples[0]) ? MOTECH_OK : MOTECH_ERR_IO;
}

/**
 * The SDL pull callback: feeds the stream the frames the device wants. After a failure SDL plays silence for what is
 * missing and the next call tries again, so the mixer keeps taking its commands.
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
    if (additional <= 0)
        return;
    const size_t frame_bytes = (size_t)device->src_channels * sizeof(int16_t);
    size_t frames = ((size_t)additional + frame_bytes - 1) / frame_bytes + RESAMPLER_AHEAD;
    while (frames) {
        const size_t count = frames < BLOCK_FRAMES ? frames : BLOCK_FRAMES;
        const int fed = feed(device, stream, count);
        if (fed != MOTECH_OK) {
            int none = MOTECH_OK;
            atomic_compare_exchange_strong_explicit(&device->status, &none, fed, memory_order_acq_rel,
                                                    memory_order_acquire);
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

int S_OutSdlStop(S_OutSdl *device)
{
    if (!device)
        return MOTECH_ERR_INVALID;
    /* SDL pauses under the lock of the device, which its thread holds across a callback. */
    if (!SDL_PauseAudioStreamDevice(device->stream)) {
        note_error("SDL_PauseAudioStreamDevice");
        return MOTECH_ERR_IO;
    }
    return MOTECH_OK;
}

/**
 * Sets up an open stream and starts to feed it, unless it is to stay stopped.
 *
 * @param device The device, its stream open and its output stage made.
 * @param sample_rate The stream rate in Hz.
 * @param config Whether to start silent and whether to start at all.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a rate the limiter refuses or MOTECH_ERR_IO, with the reason noted.
 */
static int start_stream(S_OutSdl *device, uint32_t sample_rate, const S_OutSdlConfig *config)
{
    device->src_channels = device->stage ? (int)motech_spatial_output_channels(device->stage) : 2;
    const int limited = S_FinalStageOpen(&device->final, (uint32_t)device->src_channels, sample_rate);
    if (limited != MOTECH_OK) {
        note_text("the limiter takes no rate of %u Hz", (unsigned)sample_rate);
        return limited;
    }
    const SDL_AudioSpec source = {.format = SDL_AUDIO_S16, .channels = device->src_channels, .freq = (int)sample_rate};
    if (!SDL_SetAudioStreamFormat(device->stream, &source, nullptr)) {
        note_error("SDL_SetAudioStreamFormat");
        return MOTECH_ERR_IO;
    }
    if (!SDL_SetAudioStreamGetCallback(device->stream, pull_audio, device)) {
        note_error("SDL_SetAudioStreamGetCallback");
        return MOTECH_ERR_IO;
    }
    if (config->muted && S_OutSdlSetGain(device, 0.0f) != MOTECH_OK)
        return MOTECH_ERR_IO;
    /* SDL opens a stream paused. */
    if (!config->stopped && !SDL_ResumeAudioStreamDevice(device->stream)) {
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
        status = start_stream(device, sample_rate, config);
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
 * Takes the first failure of the callback since the last call.
 *
 * @param device The device.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_OutSdlStatus(S_OutSdl *device)
{
    return device ? atomic_exchange_explicit(&device->status, MOTECH_OK, memory_order_acq_rel) : MOTECH_ERR_INVALID;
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
