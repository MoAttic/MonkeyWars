/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real s_out_sdl.c over fake SDL calls: every refusal of an open with its cause and what it
 * gives back, the device list, and the pull callback with its crossfeed, which leaves the
 * music alone, its surround spread and the way back from a failure. No SDL is linked. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "audio/s_out_sdl.h"
#include "check.h"
#include "motech/status.h"
#include "../test_text.h"

struct SDL_AudioStream {
    int live;
};

/** What the fake SDL answers, and what it was asked. */
static struct {
    bool init_fails, hint_fails, open_fails, format_fails, set_format_fails, set_callback_fails,
        resume_fails, pause_fails, gain_fails, put_fails;
    bool audio_up;
    int resumes, pauses;
    int device_channels;
    const char *const *names; /* the playback devices */
    int count;
    int inits, quits, opens, destroys, puts;
    int lists; /* device lists handed out and not given back */
    SDL_AudioDeviceID opened;
    SDL_AudioDeviceID wanted; /* the id the open looks up first */
    int asked_channels; /* 0 when no layout was asked */
    char frames[16];    /* the buffer asked for, empty for the system's own */
    float gain;
    float resumed_gain; /* the gain at the latest resume */
    SDL_AudioSpec source;
    SDL_AudioStreamCallback callback;
    void *userdata;
    int put_bytes;
    int16_t first_put[16];
} sdl;

static SDL_AudioStream the_stream;
static SDL_AudioDeviceID the_list[16];
static int calloc_countdown;

/* the two names --wrap=calloc links by */
void *libc_calloc(size_t count, size_t size) __asm__("__real_calloc");
void *counted_calloc(size_t count, size_t size) __asm__("__wrap_calloc");

void *counted_calloc(size_t count, size_t size) {
    if (calloc_countdown > 0) {
        calloc_countdown--;
        if (calloc_countdown == 0)
            return nullptr;
    }
    return libc_calloc(count, size);
}

const char *SDL_GetError(void) {
    return "fake cause";
}

bool SDL_InitSubSystem(SDL_InitFlags flags) {
    CHECK(flags == SDL_INIT_AUDIO);
    if (sdl.init_fails)
        return false;
    sdl.inits++;
    return true;
}

void SDL_QuitSubSystem(SDL_InitFlags flags) {
    CHECK(flags == SDL_INIT_AUDIO);
    sdl.quits++;
}

SDL_InitFlags SDL_WasInit(SDL_InitFlags flags) {
    return sdl.audio_up ? flags : 0;
}

SDL_AudioDeviceID *SDL_GetAudioPlaybackDevices(int *count) {
    *count = sdl.count;
    if (!sdl.names)
        return nullptr;
    CHECK(sdl.count < 16);
    for (int i = 0; i < sdl.count; i++)
        the_list[i] = (SDL_AudioDeviceID)(100 + i);
    the_list[sdl.count] = 0;
    sdl.lists++;
    return the_list;
}

/* the list is static, so this only takes the account of it */
void SDL_free(void *mem) {
    if (mem) {
        CHECK(mem == the_list && sdl.lists > 0);
        sdl.lists--;
    }
}

const char *SDL_GetAudioDeviceName(SDL_AudioDeviceID devid) {
    return sdl.names[devid - 100];
}

bool SDL_SetHint(const char *name, const char *value) {
    CHECK(strcmp(name, SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES) == 0);
    Test_Text(sdl.frames, sizeof sdl.frames, "%s", value ? value : "");
    return !sdl.hint_fails;
}

bool SDL_SetAudioStreamGain(SDL_AudioStream *stream, float gain) {
    CHECK(stream == &the_stream);
    if (sdl.gain_fails)
        return false;
    sdl.gain = gain;
    return true;
}

float SDL_GetAudioStreamGain(SDL_AudioStream *stream) {
    CHECK(stream == &the_stream);
    return sdl.gain;
}

SDL_AudioStream *SDL_OpenAudioDeviceStream(SDL_AudioDeviceID devid, const SDL_AudioSpec *spec,
                                           SDL_AudioStreamCallback callback, void *userdata) {
    CHECK(!callback && !userdata);
    sdl.opened = devid;
    sdl.asked_channels = spec ? spec->channels : 0;
    if (sdl.open_fails)
        return nullptr;
    sdl.opens++;
    the_stream.live++;
    return &the_stream;
}

SDL_AudioDeviceID SDL_GetAudioStreamDevice(SDL_AudioStream *stream) {
    CHECK(stream == &the_stream);
    return 7;
}

bool SDL_GetAudioDeviceFormat(SDL_AudioDeviceID devid, SDL_AudioSpec *spec, int *sample_frames) {
    /* asked before the open by the id of the list, after it by the id of the stream */
    CHECK(devid == (the_stream.live ? 7 : sdl.wanted) && !sample_frames);
    *spec =
        (SDL_AudioSpec){.format = SDL_AUDIO_S16, .channels = sdl.device_channels, .freq = 48000};
    return !sdl.format_fails;
}

bool SDL_SetAudioStreamFormat(SDL_AudioStream *stream, const SDL_AudioSpec *src_spec,
                              const SDL_AudioSpec *dst_spec) {
    CHECK(stream == &the_stream && !dst_spec);
    sdl.source = *src_spec;
    return !sdl.set_format_fails;
}

bool SDL_SetAudioStreamGetCallback(SDL_AudioStream *stream, SDL_AudioStreamCallback callback,
                                   void *userdata) {
    CHECK(stream == &the_stream);
    sdl.callback = callback;
    sdl.userdata = userdata;
    return !sdl.set_callback_fails;
}

bool SDL_ResumeAudioStreamDevice(SDL_AudioStream *stream) {
    CHECK(stream == &the_stream);
    sdl.resumed_gain = sdl.gain;
    sdl.resumes++;
    return !sdl.resume_fails;
}

bool SDL_PauseAudioStreamDevice(SDL_AudioStream *stream) {
    CHECK(stream == &the_stream);
    sdl.pauses++;
    return !sdl.pause_fails;
}

void SDL_DestroyAudioStream(SDL_AudioStream *stream) {
    CHECK(stream == &the_stream && the_stream.live == 1);
    the_stream.live--;
    sdl.destroys++;
}

bool SDL_PutAudioStreamData(SDL_AudioStream *stream, const void *buf, int len) {
    CHECK(stream == &the_stream && len > 0);
    if (sdl.puts++ == 0)
        memcpy(sdl.first_put, buf,
               (size_t)len < sizeof sdl.first_put ? (size_t)len : sizeof sdl.first_put);
    sdl.put_bytes += len;
    return !sdl.put_fails;
}

/** What the pull hands out, and how it misbehaves. */
typedef struct Source {
    int16_t left, right;             /* of the game bus */
    int16_t music_left, music_right; /* of the music bus */
    int result; /* 0 to return the frame count */
    int pulls;
    size_t frames;
} Source;

static int pull(void *self, const S_Buses *out, size_t frames) {
    Source *source = self;
    source->pulls++;
    source->frames += frames;
    for (size_t i = 0; i < frames; i++) {
        out->game[2 * i] = (float)source->left / 32768.0f;
        out->game[2 * i + 1] = (float)source->right / 32768.0f;
        out->music[2 * i] = (float)source->music_left / 32768.0f;
        out->music[2 * i + 1] = (float)source->music_right / 32768.0f;
    }
    return source->result ? source->result : (int)frames;
}

static void reset(int channels) {
    CHECK(the_stream.live == 0 && sdl.inits == sdl.quits && sdl.lists == 0);
    memset(&sdl, 0, sizeof sdl);
    sdl.device_channels = channels;
    sdl.wanted = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
}

static S_OutSdl *open_device(int channels, bool spatial, Source *source) {
    const S_OutSdlConfig config = {.device = "auto", .channels = channels, .spatial = spatial};
    S_OutSdl *device = nullptr;
    CHECK(S_OutSdlOpen(&device, 22050, &config, pull, source) == MOTECH_OK && device);
    CHECK(S_OutSdlError()[0] == '\0' && S_OutSdlStatus(device) == MOTECH_OK);
    return device;
}

static void check_invalid(void) {
    reset(2);
    Source source = {0};
    const S_OutSdlConfig good = {.device = "auto"};
    const S_OutSdlConfig bad[] = {{.device = "auto", .channels = -1},
                                  {.device = "auto", .channels = 9},
                                  {.device = "auto", .channels = 4},
                                  {.device = "auto", .frames = -1},
                                  {.channels = 2}};
    CHECK(S_OutSdlOpen(nullptr, 22050, &good, pull, &source) == MOTECH_ERR_INVALID);
    S_OutSdl *device = nullptr;
    CHECK(S_OutSdlOpen(&device, 22050, &good, nullptr, &source) == MOTECH_ERR_INVALID && !device);
    CHECK(S_OutSdlOpen(&device, 0, &good, pull, &source) == MOTECH_ERR_INVALID);
    CHECK(S_OutSdlOpen(&device, UINT32_MAX, &good, pull, &source) == MOTECH_ERR_INVALID);
    CHECK(S_OutSdlOpen(&device, 22050, nullptr, pull, &source) == MOTECH_ERR_INVALID);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(S_OutSdlOpen(&device, 22050, &bad[i], pull, &source) == MOTECH_ERR_INVALID &&
              !device);
    CHECK(sdl.inits == 0);
    CHECK(S_OutSdlStatus(nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_OutSdlNativeChannels(nullptr) == 0 &&
          S_OutSdlSetGain(nullptr, 1.0f) == MOTECH_ERR_INVALID);
    S_OutSdlClose(nullptr);
    CHECK(sdl.quits == 0 && sdl.destroys == 0);
}

/** An open that fails with a status and a cause and gives back the stream and the subsystem it
 * took. */
static void refused(const S_OutSdlConfig *config, int status, const char *cause) {
    Source source = {0};
    S_OutSdl *device = nullptr;
    CHECK(S_OutSdlOpen(&device, 22050, config, pull, &source) == status && !device);
    CHECK(strcmp(S_OutSdlError(), cause) == 0);
    CHECK(the_stream.live == 0 && sdl.inits == sdl.quits && sdl.opens == sdl.destroys &&
          sdl.lists == 0);
}

static void check_refusals(void) {
    const S_OutSdlConfig plain = {.device = "auto"};
    reset(2);
    sdl.init_fails = true;
    refused(&plain, MOTECH_ERR_IO, "SDL_InitSubSystem(audio): fake cause");

    reset(2);
    calloc_countdown = 1;
    refused(&plain, MOTECH_ERR_NOMEM, "");
    CHECK(sdl.inits == 1);

    reset(2);
    const S_OutSdlConfig unknown = {.device = "headset"};
    refused(&unknown, MOTECH_ERR_IO, "no playback device is named headset");
    static const char *const names[] = {nullptr, "speakers"};
    sdl.names = names;
    sdl.count = 2;
    refused(&unknown, MOTECH_ERR_IO, "no playback device is named headset");
    CHECK(sdl.opens == 0);

    static const char *const causes[] = {
        "SDL_SetHint(sample frames): fake cause", "SDL_OpenAudioDeviceStream: fake cause",
        "SDL_GetAudioDeviceFormat: fake cause", "SDL_SetAudioStreamFormat: fake cause",
        "SDL_SetAudioStreamGetCallback: fake cause", "SDL_ResumeAudioStreamDevice: fake cause"};
    for (size_t i = 0; i < sizeof causes / sizeof causes[0]; i++) {
        reset(2);
        bool *const flags[] = {&sdl.hint_fails,       &sdl.open_fails,         &sdl.format_fails,
                               &sdl.set_format_fails, &sdl.set_callback_fails, &sdl.resume_fails};
        *flags[i] = true;
        refused(&plain, MOTECH_ERR_IO, causes[i]);
    }

    reset(2);
    const S_OutSdlConfig six = {.device = "auto", .channels = 6};
    refused(&six, MOTECH_ERR_UNSUPPORTED,
            "the device opened with 2 channels, not the 6 asked for");
    CHECK(sdl.asked_channels == 6);
    reset(2);
    const S_OutSdlConfig mono = {.device = "auto", .channels = 1, .spatial = true};
    refused(&mono, MOTECH_ERR_UNSUPPORTED,
            "spatial audio needs a stereo, 5.1 or 7.1 layout, this one has 1 channels");
    reset(4);
    const S_OutSdlConfig four = {.device = "auto", .spatial = true};
    refused(&four, MOTECH_ERR_UNSUPPORTED,
            "spatial audio needs a stereo, 5.1 or 7.1 layout, this one has 4 channels");
}

static void check_muted_open(void) {
    reset(2);
    Source source = {0};
    const S_OutSdlConfig muted = {.device = "auto", .muted = true};
    S_OutSdl *device = nullptr;
    sdl.gain = 1.0f;
    CHECK(S_OutSdlOpen(&device, 22050, &muted, pull, &source) == MOTECH_OK);
    CHECK(sdl.resumed_gain == 0.0f); /* silent before the device starts */
    S_OutSdlClose(device);
    reset(2);
    sdl.gain_fails = true;
    refused(&muted, MOTECH_ERR_IO, "SDL_SetAudioStreamGain: fake cause");
}

/** A stopped open never starts the device, and a stop pauses a started one. */
static void check_stop(void) {
    reset(2);
    Source source = {0};
    const S_OutSdlConfig stopped = {.device = "auto", .stopped = true};
    S_OutSdl *device = nullptr;
    CHECK(S_OutSdlOpen(&device, 22050, &stopped, pull, &source) == MOTECH_OK);
    CHECK(sdl.resumes == 0 && sdl.pauses == 0);
    S_OutSdlClose(device);

    reset(2);
    device = open_device(0, false, &source);
    CHECK(sdl.resumes == 1);
    CHECK(S_OutSdlStop(nullptr) == MOTECH_ERR_INVALID && sdl.pauses == 0);
    CHECK(S_OutSdlStop(device) == MOTECH_OK && sdl.pauses == 1);
    sdl.pause_fails = true;
    CHECK(S_OutSdlStop(device) == MOTECH_ERR_IO);
    CHECK(strcmp(S_OutSdlError(), "SDL_PauseAudioStreamDevice: fake cause") == 0);
    S_OutSdlClose(device);
}

static void check_devices(void) {
    reset(2);
    char longest[S_OUT_DEVICE_NAME + 1];
    memset(longest, 'x', sizeof longest - 1);
    longest[S_OUT_DEVICE_NAME] = '\0';
    const char *names[] = {"speakers",         nullptr,    "",       longest,
                           "a \"quoted\" one", "speakers", "phones", "dock"};
    sdl.names = names;
    sdl.count = 8;
    char list[4][S_OUT_DEVICE_NAME];
    CHECK(S_OutSdlDevices(list, 4) == 0); /* the subsystem is down */
    sdl.audio_up = true;
    CHECK(S_OutSdlDevices(list, 4) == 3);
    CHECK(strcmp(list[0], "speakers") == 0 && strcmp(list[1], "phones") == 0 &&
          strcmp(list[2], "dock") == 0);
    CHECK(S_OutSdlDevices(list, 2) == 2);
    CHECK(S_OutSdlDevices(list, 0) == 0);
    CHECK(sdl.lists == 0);
    sdl.names = nullptr;
    CHECK(S_OutSdlDevices(list, 4) == 0);

    sdl.names = names;
    Source source = {0};
    const S_OutSdlConfig phones = {.device = "phones"};
    S_OutSdl *device = nullptr;
    sdl.wanted = 106;
    CHECK(S_OutSdlOpen(&device, 22050, &phones, pull, &source) == MOTECH_OK && sdl.opened == 106);
    S_OutSdlClose(device);
    sdl.wanted = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    const S_OutSdlConfig buffered = {.device = "auto", .frames = 256};
    CHECK(S_OutSdlOpen(&device, 22050, &buffered, pull, &source) == MOTECH_OK);
    CHECK(sdl.opened == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK && strcmp(sdl.frames, "256") == 0);
    CHECK(S_OutSdlSetGain(device, 0.25f) == MOTECH_OK && sdl.gain == 0.25f);
    sdl.gain_fails = true;
    CHECK(S_OutSdlSetGain(device, 1.0f) == MOTECH_ERR_IO && sdl.gain == 0.25f);
    CHECK(strcmp(S_OutSdlError(), "SDL_SetAudioStreamGain: fake cause") == 0);
    S_OutSdlClose(device);
}

/** Runs the pull callback as the audio thread would. */
static void want(int additional) {
    sdl.puts = 0;
    sdl.put_bytes = 0;
    sdl.callback(sdl.userdata, &the_stream, additional, additional);
}

/** Headphones: the music keeps its sides and its level while the game bus gets the crossfeed, and the
 * one limiter takes the sum of both. */
static void check_music_on_headphones(void) {
    reset(2);
    Source source = {.music_left = 10000};
    S_OutSdl *device = open_device(2, true, &source);
    for (int i = 0; i < 8; i++) {
        want(64);
        for (size_t f = 0; f < 8; f++)
            CHECK(sdl.first_put[2 * f] == 10000 && sdl.first_put[2 * f + 1] == 0);
    }
    /* a game sound on the left reaches the right ear too, on top of the music there */
    source = (Source){.left = 10000, .music_right = 5000};
    want(64);
    CHECK(sdl.first_put[0] == 7800 && sdl.first_put[1] == 5000);
    for (int i = 0; i < 4; i++)
        want(64);
    CHECK(sdl.first_put[0] == 7800 && sdl.first_put[1] > 7916 && sdl.first_put[1] <= 8000);
    /* each bus is under the ceiling and their sum is not */
    source = (Source){.left = 20000, .right = 20000, .music_left = 20000, .music_right = 20000};
    for (int i = 0; i < 8; i++)
        want(64);
    CHECK(sdl.puts == 1 && sdl.put_bytes == 24 * 2 * (int)sizeof(int16_t));
    for (size_t side = 0; side < 2; side++)
        CHECK(sdl.first_put[side] >= S_PEAK_16 - 1 && sdl.first_put[side] <= S_PEAK_16);
    S_OutSdlClose(device);
}

/** Without the crossfeed the two buses play as one: plain stereo adds them up and surround spreads both. */
static void check_music_elsewhere(void) {
    reset(2);
    Source source = {.left = 1000, .right = 500, .music_left = 200, .music_right = 2000};
    S_OutSdl *device = open_device(0, false, &source);
    want(64);
    CHECK(sdl.first_put[0] == 1200 && sdl.first_put[1] == 2500);
    source = (Source){.left = 20000, .right = 20000, .music_left = 20000, .music_right = 20000};
    want(64);
    CHECK(sdl.first_put[0] == S_PEAK_16 && sdl.first_put[1] == S_PEAK_16);
    S_OutSdlClose(device);

    reset(6);
    source = (Source){.left = 1000, .music_right = 2000};
    device = open_device(6, true, &source);
    want(12);
    const int16_t *f = sdl.first_put;
    CHECK(f[0] == 1000 && f[1] == 2000 && f[2] == 1050 && f[3] == 0 && f[4] == 500 && f[5] == 1000);
    S_OutSdlClose(device);

    /* a stereo layout on a wider device is headphones too */
    reset(6);
    source = (Source){.music_left = 10000};
    device = open_device(2, true, &source);
    want(64);
    want(64);
    CHECK(sdl.source.channels == 2 && sdl.first_put[0] == 10000 && sdl.first_put[1] == 0);
    S_OutSdlClose(device);
}

static void check_callback(void) {
    reset(2);
    Source source = {.left = 1000, .right = 2000};
    S_OutSdl *device = open_device(0, false, &source);
    CHECK(sdl.frames[0] == '\0');
    CHECK(sdl.asked_channels == 0 && sdl.source.channels == 2 && sdl.source.freq == 22050);
    CHECK(S_OutSdlNativeChannels(device) == 2);
    want(0);
    want(-4);
    CHECK(source.pulls == 0);
    want(1); /* a part of a frame is a whole one, and the resampler reads ahead */
    CHECK(source.frames == 9 && sdl.put_bytes == 36 && sdl.first_put[0] == 1000 &&
          sdl.first_put[1] == 2000);
    source.frames = 0;
    want(4000);
    CHECK(source.frames == 1008 && sdl.puts == 2 && sdl.put_bytes == 4032);
    S_OutSdlClose(device);

    reset(2);
    source = (Source){.left = 10000, .right = 0};
    device = open_device(2, true, &source);
    want(64);
    CHECK(sdl.first_put[0] == 7800 &&
          sdl.first_put[1] == 0); /* the far ear hears nothing before its delay */
    for (int i = 0; i < 4; i++)
        want(64);
    CHECK(sdl.first_put[0] == 7800 && sdl.first_put[1] > 2916 && sdl.first_put[1] <= 3000);
    /* a full scale mix comes out of the crossfeed at 1.08 and is turned down on both sides alike */
    source = (Source){.left = 32767, .right = 32767};
    for (int i = 0; i < 8; i++)
        want(64);
    for (size_t side = 0; side < 2; side++)
        CHECK(sdl.first_put[side] >= S_PEAK_16 - 1 && sdl.first_put[side] <= S_PEAK_16);
    S_OutSdlClose(device);

    for (int channels = 6; channels <= 8; channels += 2) {
        reset(channels);
        source = (Source){.left = 1000, .right = 2000};
        device = open_device(channels, true, &source);
        CHECK(sdl.source.channels == channels);
        want(channels * 2);
        CHECK(sdl.put_bytes == 9 * channels * 2);
        const int16_t *f = sdl.first_put;
        CHECK(f[0] == 1000 && f[1] == 2000 && f[2] == 1050 && f[3] == 0);
        CHECK(f[4] == (channels == 6 ? 500 : 350) && f[5] == (channels == 6 ? 1000 : 700));
        if (channels == 8)
            CHECK(f[6] == 500 && f[7] == 1000);
        source = (Source){.left = 32767, .right = 32767};
        want(channels * 2);
        /* the fronts stand at the ceiling and the centre keeps its share of them */
        CHECK(sdl.first_put[0] == S_PEAK_16 && sdl.first_put[1] == S_PEAK_16);
        CHECK(sdl.first_put[2] >= 19267 && sdl.first_put[2] <= 19268);
        S_OutSdlClose(device);
    }

    /* a failed pull or put tells its status once, and the next callback pulls again */
    static const struct {
        int result, status;
        bool put_fails;
    } faults[] = {{MOTECH_ERR_CONTRACT, MOTECH_ERR_CONTRACT, false},
                  {3, MOTECH_ERR_IO, false},
                  {0, MOTECH_ERR_IO, true}};
    for (size_t i = 0; i < sizeof faults / sizeof faults[0]; i++) {
        reset(2);
        source = (Source){.result = faults[i].result};
        device = open_device(0, false, &source);
        sdl.put_fails = faults[i].put_fails;
        want(4000);
        CHECK(source.pulls == 1 && sdl.puts == (faults[i].put_fails ? 1 : 0));
        want(4000);
        CHECK(source.pulls == 2);
        CHECK(S_OutSdlStatus(device) == faults[i].status && S_OutSdlStatus(device) == MOTECH_OK);
        source = (Source){.left = 1000, .right = 2000};
        sdl.put_fails = false;
        want(4000);
        CHECK(sdl.put_bytes == 4032 && S_OutSdlStatus(device) == MOTECH_OK);
        S_OutSdlClose(device);
    }
}

int main(void) {
    check_invalid();
    check_refusals();
    check_muted_open();
    check_stop();
    check_devices();
    check_callback();
    check_music_on_headphones();
    check_music_elsewhere();
    reset(2);
    return 0;
}
