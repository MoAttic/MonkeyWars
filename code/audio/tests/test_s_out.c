/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The SDL3 playback stream reconfigured live on the dummy audio driver: the device reopens with a layout and a spatial
 * mode over the same pull context, so what the pull holds (the mixer, its music and volumes) is untouched, and a layout
 * or mode the device does not suit is refused with its cause and opens nothing. */
#include "audio/s_out_sdl.h"
#include "motech/status.h"

#include <SDL3/SDL.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** Ends the test with the description of the first check that did not hold. */
#define check(condition, description)                                  \
    do {                                                               \
        if (!(condition)) {                                            \
            (void)fprintf(stderr, "FAIL: %s\n", (description));        \
            exit(1);                                                   \
        }                                                              \
    } while (0)

/** The pull context stands in for the mixer: it counts frames and keeps a value that must survive a reopen. */
typedef struct Mixer {
    _Atomic uint64_t frames;
    int music_position;
    float volume;
} Mixer;

static int pull(void *self, int16_t *out, size_t frames) {
    Mixer *mixer = self;
    for (size_t i = 0; i < frames * 2; ++i)
        out[i] = (int16_t)((i & 1u) ? 1000 : 2000);
    atomic_fetch_add(&mixer->frames, frames);
    return (int)frames;
}

/**
 * Waits until the stream has pulled more frames than before, up to two seconds.
 *
 * @param mixer The pull context.
 * @param before The frame count to pass.
 * @return True when the stream pulled.
 */
static bool pulled_past(Mixer *mixer, uint64_t before) {
    for (int i = 0; i < 200; ++i) {
        if (atomic_load(&mixer->frames) > before)
            return true;
        SDL_Delay(10);
    }
    return false;
}

/**
 * Plays a constant sound at the mixer's rate through SDL's disk driver and checks what the device was handed: after the first
 * sound no sample is silent. SDL mixes silence into every frame the stream comes up short.
 *
 * @param block The frames the device asks for at a time.
 */
static void check_no_hole(const char *block) {
    const char *path = "s_test_out.raw";
    (void)SDL_setenv_unsafe("SDL_AUDIODRIVER", "disk", 1);
    SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, path);
    SDL_SetHint(SDL_HINT_AUDIO_DISK_TIMESCALE, "0.1");
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, block);
    Mixer mixer = {0};
    S_OutSdl *device = nullptr;
    const S_OutSdlConfig stereo = {.device = "auto", .channels = 2};
    check(S_OutSdlOpen(&device, 22050, &stereo, pull, &mixer) == MOTECH_OK && device, "the disk stream opens");
    check(pulled_past(&mixer, 40000), "the disk stream pulls two seconds");
    S_OutSdlClose(device);
    size_t bytes = 0;
    int16_t *samples = SDL_LoadFile(path, &bytes);
    check(samples && bytes > (size_t)40000 * 4,"the device wrote its sound");
    const size_t frames = bytes / 4;
    size_t first = 0, holes = 0;
    while (first < frames && samples[2 * first] < 1900)
        ++first;
    for (size_t i = first; i < frames; ++i)
        holes += samples[2 * i] < 1900 || samples[2 * i + 1] < 900;
    if (first > 64 || holes)
        (void)fprintf(stderr, "block %s: sound from frame %zu, %zu of %zu frames silent after it\n", block, first, holes, frames);
    check(first <= 64 && holes == 0, "the device never runs short of sound");
    SDL_free(samples);
    (void)SDL_RemovePath(path);
    SDL_ResetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES);
}

int main(void) {
    static const char *const blocks[] = {"128", "441", "512", "1024"};
    for (size_t i = 0; i < sizeof blocks / sizeof blocks[0]; ++i)
        check_no_hole(blocks[i]);
    (void)SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
    Mixer mixer = {.music_position = 4242, .volume = 0.8f};
    S_OutSdl *device = nullptr;
    const S_OutSdlConfig first = {.device = "auto", .channels = 0};
    check(S_OutSdlOpen(&device, 48000, &first, pull, &mixer) == MOTECH_OK && device, "the default stream opens");
    check(S_OutSdlChannels(device) >= 1, "the device reports its channels");
    check(pulled_past(&mixer, 0), "the device pulls the mixer");
    char names[4][S_OUT_DEVICE_NAME] = {""};
    const int named = S_OutSdlDevices(names, 4);
    check(named >= 1 && named <= 4 && names[0][0], "the open audio names its playback devices");
    check(S_OutSdlDevices(names, 0) == 0, "no room takes no name");
    S_OutSdlClose(device);
    check(S_OutSdlDevices(names, 4) == 0, "closed audio names no device");
    const S_OutSdlConfig by_name = {.device = names[0], .channels = 0};
    check(S_OutSdlOpen(&device, 48000, &by_name, pull, &mixer) == MOTECH_OK && device, "a listed name opens its device");
    S_OutSdlClose(device);

    /* Reopen with a stereo crossfeed over the same mixer. */
    uint64_t before = atomic_load(&mixer.frames);
    const S_OutSdlConfig headphones = {.device = "auto", .channels = 2, .spatial = true};
    check(S_OutSdlOpen(&device, 48000, &headphones, pull, &mixer) == MOTECH_OK && S_OutSdlChannels(device) == 2,
          "a stereo stream with spatial audio opens");
    check(S_OutSdlNativeChannels(device) >= 1, "the device reports its own channels");
    check(S_OutSdlSetGain(device, 0.0f) == MOTECH_OK && S_OutSdlGain(device) == 0.0f, "the stream mutes");
    check(S_OutSdlSetGain(nullptr, 0.0f) == MOTECH_ERR_INVALID && S_OutSdlGain(nullptr) == -1.0f, "no stream no gain");
    check(pulled_past(&mixer, before), "the new stream pulls the same mixer");
    check(mixer.music_position == 4242 && mixer.volume == 0.8f, "the music position and the volume are untouched");
    S_OutSdlClose(device);

    /* And a 5.1 surround stream. */
    before = atomic_load(&mixer.frames);
    const S_OutSdlConfig surround = {.device = "auto", .channels = 6, .spatial = true};
    check(S_OutSdlOpen(&device, 48000, &surround, pull, &mixer) == MOTECH_OK && S_OutSdlChannels(device) == 6,
          "a 5.1 stream with surround opens");
    check(pulled_past(&mixer, before), "the 5.1 stream pulls the same mixer");
    check(S_OutSdlStatus(device) == MOTECH_OK, "the pull keeps feeding");
    S_OutSdlClose(device);

    before = atomic_load(&mixer.frames);
    const S_OutSdlConfig big = {.device = "auto", .channels = 8, .spatial = true};
    check(S_OutSdlOpen(&device, 48000, &big, pull, &mixer) == MOTECH_OK && S_OutSdlChannels(device) == 8 &&
              pulled_past(&mixer, before),
          "a 7.1 stream with surround opens");
    S_OutSdlClose(device);

    /* Refusals open nothing and name the cause. */
    device = nullptr;
    const S_OutSdlConfig missing = {.device = "No Such Device", .channels = 0};
    check(S_OutSdlOpen(&device, 48000, &missing, pull, &mixer) == MOTECH_ERR_IO && !device, "a missing device is refused");
    check(strstr(S_OutSdlError(), "no playback device is named No Such Device") != nullptr,
          "the refusal names the device");
    const S_OutSdlConfig mono = {.device = "auto", .channels = 1, .spatial = true};
    check(S_OutSdlOpen(&device, 48000, &mono, pull, &mixer) == MOTECH_ERR_UNSUPPORTED && !device,
          "spatial audio on a mono device is refused");
    check(strstr(S_OutSdlError(), "spatial audio needs a stereo, 5.1 or 7.1 layout") != nullptr,
          "the refusal says what spatial audio needs");

    /* A device that is wider than the layout asked for takes it: a second stream holds the device at 5.1. */
    S_OutSdl *wide = nullptr;
    const S_OutSdlConfig six = {.device = "auto", .channels = 6};
    check(S_OutSdlOpen(&wide, 48000, &six, pull, &mixer) == MOTECH_OK, "a 5.1 stream holds the device");
    before = atomic_load(&mixer.frames);
    check(S_OutSdlOpen(&device, 48000, &headphones, pull, &mixer) == MOTECH_OK && S_OutSdlChannels(device) == 6 &&
              pulled_past(&mixer, before),
          "headphones with spatial audio play on a 5.1 device");
    S_OutSdlClose(device);
    S_OutSdlClose(wide);
    device = nullptr;
    check(S_OutSdlOpen(&device, 48000, nullptr, pull, &mixer) == MOTECH_ERR_INVALID, "no config is invalid");
    const S_OutSdlConfig odd = {.device = "auto", .channels = 9};
    check(S_OutSdlOpen(&device, 48000, &odd, pull, &mixer) == MOTECH_ERR_INVALID, "too many channels are invalid");
    check(S_OutSdlOpen(&device, 0, &first, pull, &mixer) == MOTECH_ERR_INVALID, "a zero rate is invalid");
    check(S_OutSdlOpen(&device, UINT32_MAX, &first, pull, &mixer) == MOTECH_ERR_INVALID, "a rate past int is invalid");

    /* After the refusals the first layout still opens: nothing was left behind. */
    before = atomic_load(&mixer.frames);
    check(S_OutSdlOpen(&device, 48000, &first, pull, &mixer) == MOTECH_OK && pulled_past(&mixer, before),
          "the stream opens again after the refusals");
    S_OutSdlClose(device);
    return 0;
}
