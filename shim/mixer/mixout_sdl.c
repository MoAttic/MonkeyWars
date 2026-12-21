/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mixout_sdl.h"
#include "mixout_hrtf.h"
#include "mixout_route.h"
#include "../../code/audio/audio_sink.h"
#include "../../code/audio/snd_sdl.h"
#include "../../code/sys/audio_dsp.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BLOCK = 512 };

struct MixoutSdl {
    SDL_AudioStream *stream;
    SDL_AudioDeviceID physical_id; /* physical device opened, or SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK */
    SDL_AudioDeviceID stream_id;   /* logical device id reported by SDL_GetAudioStreamDevice(stream) */
    bool explicit_device;          /* true when opened on a requested named device */
    MixoutConfig config;           /* as opened, with device pointing at name */
    char name[MIXOUT_DEVICE_NAME];
    char active_name[MIXOUT_DEVICE_NAME];
    MixoutLayout output;        /* the layout of the stream */
    size_t output_channels;
    MixoutRoute route;
    MixoutHrtf *hrtf;
    bool routed;
    bool paused;
    bool fallback;
    AudioOpenInfo opened;          /* the driver, bound device and formats the stream came up with */
};

static bool audio_subsystem_ready;

static bool ensure_audio_subsystem(void)
{
    if (audio_subsystem_ready) return true;
    mw_audio_name_hints();
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        mw_audio_init_failed();
        return false;
    }
    audio_subsystem_ready = true;
    return true;
}

bool mixout_sdl_init(void)
{
    return ensure_audio_subsystem();
}

void mixout_sdl_quit(void)
{
    if (!audio_subsystem_ready) return;
    audio_subsystem_ready = false;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

static void SDLCALL pull_audio(void *userdata, SDL_AudioStream *stream, int additional, int total)
{
    (void)total;
    if (additional <= 0) return;
    MixoutSdl *device = userdata;
    float source[BLOCK * MIXOUT_CHANNELS_MAX], processed[BLOCK * MIXOUT_CHANNELS_MAX];
    const size_t stride = device->output_channels * sizeof(float);
    size_t frames = ((size_t)additional + stride - 1) / stride + S_SDL_LOOKAHEAD_FRAMES;
    while (frames) {
        const size_t count = frames < BLOCK ? frames : BLOCK;
        const int bytes = (int)(count * stride);
        float *samples = source;
        device->config.pull(device->config.context, source, count);
        if (device->hrtf) {
            mixout_hrtf_process(device->hrtf, source, processed, count);
            samples = processed;
        } else if (device->routed) {
            mixout_route_process(&device->route, source, processed, count);
            samples = processed;
        }
        /* Every path ends in the soft limiter (unity below its knee), so a loud mix of voices bends toward full scale
         * instead of the device's converter clipping it flat. */
        Audio_SoftLimitBlock(samples, count * device->output_channels);
        if (!SDL_PutAudioStreamData(stream, samples, bytes)) break;
        frames -= count;
    }
}

MixoutResult mixout_sdl_devices(MixoutDeviceList *list)
{
    if (!list) return MIXOUT_INVALID;
    *list = (MixoutDeviceList){0};
    if (!ensure_audio_subsystem()) return MIXOUT_DEVICE_ERROR;
    int count = 0;
    SDL_AudioDeviceID *ids = SDL_GetAudioPlaybackDevices(&count);
    for (int i = 0; ids && i < count && list->count < MIXOUT_DEVICES_MAX; ++i) {
        const char *name = SDL_GetAudioDeviceName(ids[i]);
        if (name && name[0]) snprintf(list->name[list->count++], MIXOUT_DEVICE_NAME, "%s", name);
    }
    SDL_free(ids);
    return MIXOUT_OK;
}

bool mixout_sdl_has_device(const char *name)
{
    if (!name || !name[0]) return false;
    MixoutDeviceList list;
    if (mixout_sdl_devices(&list) != MIXOUT_OK || list.count <= 0) return false;
    const char *names[MIXOUT_DEVICES_MAX];
    for (int i = 0; i < list.count; ++i) names[i] = list.name[i];
    return mixout_pick_device(names, list.count, name) >= 0;
}

/* The device a saved name selects, or the system default when the name is auto or no longer listed. Audio is started. */
static SDL_AudioDeviceID pick_device(const char *wanted, SDL_AudioDeviceID *fallback_id, bool *is_explicit)
{
    int count = 0;
    SDL_AudioDeviceID *ids = SDL_GetAudioPlaybackDevices(&count);
    SDL_AudioDeviceID chosen = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    *fallback_id = (ids && count > 0) ? ids[0] : 0;
    *is_explicit = false;
    const char *names[MIXOUT_DEVICES_MAX];
    int listed = 0;
    for (; ids && listed < count && listed < MIXOUT_DEVICES_MAX; ++listed) names[listed] = SDL_GetAudioDeviceName(ids[listed]);
    /* A device named in the environment (MONKEYWARS_AUDIO_DEVICE) wins over the saved one and may be written loosely;
     * the saved name stays an exact match. When neither finds a listed device the system default plays. */
    const char *requested = Audio_EnvDevice();
    int index = requested ? Audio_MatchDevice(names, listed, requested) : -1;
    if (index < 0) {
        index = mixout_pick_device(names, listed, wanted);
        if (index >= 0 || !requested) requested = wanted;
    }
    if (requested && requested[0] && strcmp(requested, "auto")) {
        if (index >= 0)
            fprintf(stderr, "audio: playback device \"%s\" matched \"%s\"\n", requested, names[index] ? names[index] : "");
        else fprintf(stderr, "audio: playback device \"%s\" is not listed, using the system default\n", requested);
    }
    if (index >= 0) {
        chosen = ids[index];
        *is_explicit = true;
    }
    SDL_free(ids);
    return chosen;
}

static void reset_build(MixoutSdl *device)
{
    if (device->stream) {
        SDL_DestroyAudioStream(device->stream);
        device->stream = NULL;
    }
    mixout_hrtf_close(device->hrtf);
    device->hrtf = NULL;
    device->routed = false;
}

static MixoutResult build(MixoutSdl *device, SDL_AudioDeviceID id)
{
    const MixoutConfig *config = &device->config;
    MixoutMapping mapping;
    MixoutLayout output = config->output;
    if (output == MIXOUT_AUTO) {
        SDL_AudioSpec preferred;
        output = SDL_GetAudioDeviceFormat(id, &preferred, NULL) ? mixout_layout_for_channels(preferred.channels)
                                                                : MIXOUT_STEREO;
    }
    if (config->spatial == MIXOUT_SPATIAL_HRTF) output = MIXOUT_STEREO; /* two ears: headphones */
    if (mixout_mapping(output, &mapping) != MIXOUT_OK) return MIXOUT_UNSUPPORTED;
    device->output = output;
    device->output_channels = mapping.count;
    if (config->spatial == MIXOUT_SPATIAL_HRTF) {
        const MixoutResult made = mixout_hrtf_open(&device->hrtf, config->layout, config->rate, NULL);
        if (made != MIXOUT_OK) return made;
    } else if (output != config->layout) {
        const MixoutRouteMode mode = config->spatial == MIXOUT_SPATIAL_SURROUND ? MIXOUT_ROUTE_PAN : MIXOUT_ROUTE_DIRECT;
        const MixoutResult made = mixout_route_init(&device->route, config->layout, output, mode, config->rate);
        if (made != MIXOUT_OK) return made;
        device->routed = true;
    }
    const SDL_AudioSpec spec = {.format = SDL_AUDIO_F32, .channels = (int)mapping.count, .freq = config->rate};
    device->stream = SDL_OpenAudioDeviceStream(id, &spec, pull_audio, device);
    if (!device->stream || !SDL_ResumeAudioStreamDevice(device->stream)) return MIXOUT_DEVICE_ERROR;
    const SDL_AudioDeviceID dev_id = SDL_GetAudioStreamDevice(device->stream);
    const char *actual = dev_id ? SDL_GetAudioDeviceName(dev_id) : NULL;
    if (!actual || !actual[0]) actual = SDL_GetAudioDeviceName(id);
    snprintf(device->active_name, sizeof device->active_name, "%s",
             (actual && actual[0]) ? actual : (device->name[0] ? device->name : "system default"));
    /* The stream is opened at the mixer's rate and the sound server runs its own: record both, they are what the log says. */
    AudioOpenInfo *info = &device->opened;
    memset(info, 0, sizeof *info);
    Audio_Copy(info->driver, sizeof info->driver, SDL_GetCurrentAudioDriver());
    Audio_Copy(info->device, sizeof info->device, device->active_name);
    info->stream_rate = spec.freq;
    info->stream_channels = spec.channels;
    Audio_Copy(info->stream_format, sizeof info->stream_format, SDL_GetAudioFormatName(spec.format));
    SDL_AudioSpec hardware;
    if ((dev_id && SDL_GetAudioDeviceFormat(dev_id, &hardware, NULL)) || SDL_GetAudioDeviceFormat(id, &hardware, NULL)) {
        info->device_rate = hardware.freq;
        info->device_channels = hardware.channels;
        Audio_Copy(info->device_format, sizeof info->device_format, SDL_GetAudioFormatName(hardware.format));
    }
    return MIXOUT_OK;
}

MixoutResult mixout_sdl_open(const MixoutConfig *config, MixoutSdl **out)
{
    if (!out) return MIXOUT_INVALID;
    *out = NULL;
    if (!config) return MIXOUT_INVALID;
    MixoutMapping mapping;
    MixoutResult result = mixout_mapping(config->layout, &mapping);
    if (result != MIXOUT_OK) return result;
    if (config->output != MIXOUT_AUTO && (result = mixout_mapping(config->output, &mapping)) != MIXOUT_OK) return result;
    if (!config->pull || config->rate <= 0) return MIXOUT_INVALID;

    MixoutSdl *device = calloc(1, sizeof *device);
    if (!device) return MIXOUT_DEVICE_ERROR;
    if (!ensure_audio_subsystem()) {
        free(device);
        return MIXOUT_DEVICE_ERROR;
    }
    device->config = *config;
    snprintf(device->name, sizeof device->name, "%s", config->device ? config->device : "");
    device->config.device = device->name;
    SDL_AudioDeviceID fallback_id = 0;
    bool is_explicit = false;
    SDL_AudioDeviceID chosen = pick_device(device->name, &fallback_id, &is_explicit);
    result = build(device, chosen);
    /* On Windows WASAPI after a zero-device launch, SDL_EVENT_AUDIO_DEVICE_ADDED can arrive before
     * OnDefaultDeviceChanged sets SDL's default playback id. Fall back to the first live playback device. */
    if (result == MIXOUT_DEVICE_ERROR && chosen == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK && fallback_id != 0) {
        reset_build(device);
        chosen = fallback_id;
        result = build(device, chosen);
    }
    if (result != MIXOUT_OK) {
        mixout_sdl_close(device);
        return result;
    }
    device->physical_id = chosen;
    device->stream_id = SDL_GetAudioStreamDevice(device->stream);
    device->explicit_device = is_explicit;
    char line[512];
    (void)Audio_FormatOpen(line, sizeof line, &device->opened);
    fprintf(stderr, "%s\n", line);
    *out = device;
    return MIXOUT_OK;
}

MixoutResult mixout_sdl_reopen(MixoutSdl **device, const MixoutConfig *config)
{
    if (!device) return MIXOUT_INVALID;
    if (!*device) return mixout_sdl_open(config, device);
    const bool was_paused = (*device)->paused;
    MixoutConfig previous = (*device)->config;
    char previous_name[MIXOUT_DEVICE_NAME];
    snprintf(previous_name, sizeof previous_name, "%s", (*device)->name);
    previous.device = previous_name;
    mixout_sdl_close(*device);
    *device = NULL;
    const MixoutResult result = mixout_sdl_open(config, device);
    if (result == MIXOUT_OK) {
        if (was_paused) (void)mixout_sdl_pause(*device, true);
        return result;
    }
    if (mixout_sdl_open(&previous, device) != MIXOUT_OK) {
        previous.device = NULL; /* the old device is gone as well: the system default in plain stereo */
        previous.output = MIXOUT_STEREO;
        previous.spatial = MIXOUT_SPATIAL_OFF;
        if (mixout_sdl_open(&previous, device) == MIXOUT_OK && *device) (*device)->fallback = true;
    }
    if (*device && was_paused) (void)mixout_sdl_pause(*device, true);
    return result;
}

bool mixout_sdl_pause(MixoutSdl *device, bool paused)
{
    if (!device || !device->stream) return false;
    if (device->paused == paused) return true;
    if (paused) {
        if (!SDL_PauseAudioStreamDevice(device->stream)) return false;
        (void)SDL_ClearAudioStream(device->stream);
    } else {
        (void)SDL_ClearAudioStream(device->stream);
        if (!SDL_ResumeAudioStreamDevice(device->stream)) return false;
    }
    device->paused = paused;
    return true;
}

MixoutLayout mixout_sdl_output_layout(const MixoutSdl *device)
{
    return device ? device->output : MIXOUT_STEREO;
}

bool mixout_sdl_binaural(const MixoutSdl *device)
{
    return device && device->hrtf;
}

bool mixout_sdl_is_explicit(const MixoutSdl *device)
{
    return device && device->explicit_device;
}

bool mixout_sdl_owns_device(const MixoutSdl *device, uint32_t device_id)
{
    if (!device || !device_id) return false;
    if (device->stream_id && device->stream_id == (SDL_AudioDeviceID)device_id) return true;
    if (device->physical_id != SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK &&
        device->physical_id == (SDL_AudioDeviceID)device_id)
        return true;
    return false;
}

bool mixout_sdl_info(const MixoutSdl *device, MixoutSdlInfo *out)
{
    if (!device || !out) return false;
    memset(out, 0, sizeof *out);
    snprintf(out->device_name, sizeof out->device_name, "%s",
             device->active_name[0] ? device->active_name : (device->name[0] ? device->name : "system default"));
    out->sample_rate = device->config.rate;
    out->device_rate = device->opened.device_rate;
    snprintf(out->driver, sizeof out->driver, "%s", device->opened.driver);
    out->channels = (int)device->output_channels;
    out->layout = device->output;
    out->spatial = device->config.spatial;
    out->binaural = device->hrtf != NULL;
    out->paused = device->paused;
    out->fallback = device->fallback;
    return true;
}

void mixout_sdl_close(MixoutSdl *device)
{
    if (!device) return;
    reset_build(device);
    free(device);
}
