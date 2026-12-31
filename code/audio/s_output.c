/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_output.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"

/** Most playback devices listed beside the system default. */
constexpr int DEVICES_MAX = 16;

struct S_Output {
    MoTechAudioOutputApi api;
    S_OutSdl *stream;
    S_OutPullFn pull;
    void *context;
    uint32_t sample_rate;
    char device[S_OUT_DEVICE_NAME]; /* the config in force */
    uint32_t speakers;
    bool spatial;
    uint32_t latency;
    bool muted;
    bool host_clock; /* a host drives the mix, so no stream of this backend pulls */
    int native_channels; /* of the device in force */
    int listed;          /* names in the list below, read at each device_count */
    char names[DEVICES_MAX][S_OUT_DEVICE_NAME];
};

uint32_t S_OutputLayouts(int channels)
{
    uint32_t mask = 1u << (unsigned)MOTECH_SPEAKERS_AUTO;
    if (channels >= 2)
        mask |= (1u << (unsigned)MOTECH_SPEAKERS_HEADPHONES) | (1u << (unsigned)MOTECH_SPEAKERS_STEREO);
    if (channels >= 6)
        mask |= 1u << (unsigned)MOTECH_SPEAKERS_SURROUND51;
    if (channels >= 8)
        mask |= 1u << (unsigned)MOTECH_SPEAKERS_SURROUND71;
    return mask;
}

int S_OutputFrames(uint32_t latency)
{
    /* A sound server derives its cycle from the buffer: 4096 frames give one of 1024, which outlasts a late audio thread.
     * 2048 give one of 256 to 512 and leave as many holes as 1024. */
    static const int frames[MOTECH_AUDIO_LATENCY_COUNT] = {1024, 4096, 6144};
    return latency < MOTECH_AUDIO_LATENCY_COUNT ? frames[latency] : 0;
}

/** The channels a speaker layout opens with, 0 for the device's own. */
static int layout_channels(uint32_t speakers)
{
    static const int channels[MOTECH_SPEAKERS_COUNT] = {0, 2, 2, 6, 8};
    return channels[speakers];
}

/** Opens a stream for a config, silent from its first frame when the output is muted. */
static int stream_open(S_Output *output, const MoTechAudioOutputConfig *config, S_OutSdl **stream)
{
    const S_OutSdlConfig wanted = {.device = config->device,
                                   .channels = layout_channels(config->speakers),
                                   .spatial = config->spatial,
                                   .frames = S_OutputFrames(config->latency),
                                   .muted = output->muted,
                                   .stopped = output->host_clock};
    const int status = S_OutSdlOpen(stream, output->sample_rate, &wanted, output->pull, output->context);
    if (status != MOTECH_OK) {
        S_OutSdlClose(*stream);
        *stream = nullptr;
    }
    return status;
}

/** Keeps the config of the stream that just opened. */
static void keep(S_Output *output, const MoTechAudioOutputConfig *config)
{
    if (config->device != output->device)
        Com_Text(output->device, sizeof output->device, "%s", config->device);
    output->speakers = config->speakers;
    output->spatial = config->spatial;
    output->latency = config->latency;
    output->native_channels = S_OutSdlNativeChannels(output->stream);
}

static size_t api_device_count(void *self)
{
    S_Output *output = self;
    output->listed = S_OutSdlDevices(output->names, DEVICES_MAX);
    return (size_t)output->listed + 1;
}

static const char *api_device_key(void *self, size_t index)
{
    const S_Output *output = self;
    if (!index)
        return S_OUTPUT_DEFAULT_DEVICE;
    return index <= (size_t)output->listed ? output->names[index - 1] : nullptr;
}

static const char *api_device_label(void *self, size_t index)
{
    return index ? api_device_key(self, index) : "Auto";
}

static uint32_t api_speaker_layouts(void *self)
{
    const S_Output *output = self;
    return S_OutputLayouts(output->native_channels);
}

/** Tells whether the open stream already is what a config asks for. */
static bool stream_serves(const S_Output *output, const MoTechAudioOutputConfig *config)
{
    if (!output->stream || strcmp(config->device, output->device) != 0)
        return false;
    return config->speakers == output->speakers && config->spatial == output->spatial &&
           config->latency == output->latency;
}

static int api_apply(void *self, const MoTechAudioOutputConfig *config)
{
    S_Output *output = self;
    if (!config || !config->device)
        return MOTECH_ERR_INVALID;
    const bool long_name = strlen(config->device) >= sizeof output->device;
    const bool unknown = config->speakers >= MOTECH_SPEAKERS_COUNT || config->latency >= MOTECH_AUDIO_LATENCY_COUNT;
    if (long_name || unknown)
        return MOTECH_ERR_INVALID;
    if (stream_serves(output, config))
        return MOTECH_OK;
    S_OutSdlClose(output->stream);
    output->stream = nullptr;
    const int status = stream_open(output, config, &output->stream);
    if (status == MOTECH_OK) {
        keep(output, config);
        return MOTECH_OK;
    }
    (void)fprintf(stderr, "audio: output refused: %s\n", S_OutSdlError());
    const MoTechAudioOutputConfig previous = S_OutputConfig(output);
    if (stream_open(output, &previous, &output->stream) != MOTECH_OK)
        (void)fprintf(stderr, "audio: the previous output did not open again: %s\n", S_OutSdlError());
    return status;
}

static int api_set_muted(void *self, bool muted)
{
    S_Output *output = self;
    const int status = S_OutSdlSetGain(output->stream, muted ? 0.0f : 1.0f);
    if (status == MOTECH_OK)
        output->muted = muted;
    return status;
}

int S_OutputOpen(S_Output **out, uint32_t sample_rate, S_OutPullFn pull, void *context)
{
    if (!out)
        return MOTECH_ERR_INVALID;
    *out = nullptr;
    S_Output *output = calloc(1, sizeof *output);
    if (!output)
        return MOTECH_ERR_NOMEM;
    output->api = (MoTechAudioOutputApi){.self = output,
                                         .device_count = api_device_count,
                                         .device_key = api_device_key,
                                         .device_label = api_device_label,
                                         .speaker_layouts = api_speaker_layouts,
                                         .apply = api_apply,
                                         .set_muted = api_set_muted};
    output->pull = pull;
    output->context = context;
    output->sample_rate = sample_rate;
    const MoTechAudioOutputConfig first = {.device = S_OUTPUT_DEFAULT_DEVICE,
                                           .speakers = MOTECH_SPEAKERS_AUTO,
                                           .spatial = false,
                                           .latency = MOTECH_AUDIO_LATENCY_BALANCED};
    const int status = stream_open(output, &first, &output->stream);
    if (status != MOTECH_OK) {
        free(output);
        return status;
    }
    keep(output, &first);
    *out = output;
    return MOTECH_OK;
}

int S_OutputHostClock(S_Output *output)
{
    if (!output)
        return MOTECH_ERR_INVALID;
    if (output->host_clock)
        return MOTECH_OK;
    const int status = output->stream ? S_OutSdlStop(output->stream) : MOTECH_OK;
    output->host_clock = status == MOTECH_OK;
    return status;
}

int S_OutputStatus(S_Output *output)
{
    return S_OutSdlStatus(output ? output->stream : nullptr);
}

void S_OutputClose(S_Output *output)
{
    if (!output)
        return;
    S_OutSdlClose(output->stream);
    free(output);
}

const MoTechAudioOutputApi *S_OutputApi(const S_Output *output)
{
    return output ? &output->api : nullptr;
}

MoTechAudioOutputConfig S_OutputConfig(const S_Output *output)
{
    return (MoTechAudioOutputConfig){output->device, output->speakers, output->spatial, output->latency};
}
