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
        out[i] = (int16_t)((i & 1) ? 1000 : 2000);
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

int main(void) {
    (void)SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
    Mixer mixer = {.music_position = 4242, .volume = 0.8f};
    S_OutSdl *device = nullptr;
    const S_OutSdlConfig first = {.device = "auto", .channels = 0, .spatial = S_OUT_SPATIAL_OFF};
    check(S_OutSdlOpen(&device, 48000, &first, pull, &mixer) == MOTECH_OK && device, "the default stream opens");
    check(S_OutSdlChannels(device) >= 1, "the device reports its channels");
    check(pulled_past(&mixer, 0), "the device pulls the mixer");
    S_OutSdlClose(device);

    /* Reopen with a stereo crossfeed over the same mixer. */
    uint64_t before = atomic_load(&mixer.frames);
    const S_OutSdlConfig headphones = {.device = "auto", .channels = 2, .spatial = S_OUT_SPATIAL_HRTF};
    check(S_OutSdlOpen(&device, 48000, &headphones, pull, &mixer) == MOTECH_OK && S_OutSdlChannels(device) == 2,
          "a stereo stream with hrtf opens");
    check(pulled_past(&mixer, before), "the new stream pulls the same mixer");
    check(mixer.music_position == 4242 && mixer.volume == 0.8f, "the music position and the volume are untouched");
    S_OutSdlClose(device);

    /* And a 5.1 surround stream. */
    before = atomic_load(&mixer.frames);
    const S_OutSdlConfig surround = {.device = "auto", .channels = 6, .spatial = S_OUT_SPATIAL_SURROUND};
    check(S_OutSdlOpen(&device, 48000, &surround, pull, &mixer) == MOTECH_OK && S_OutSdlChannels(device) == 6,
          "a 5.1 stream with surround opens");
    check(pulled_past(&mixer, before), "the 5.1 stream pulls the same mixer");
    check(S_OutSdlStatus(device) == MOTECH_OK, "the pull keeps feeding");
    S_OutSdlClose(device);

    before = atomic_load(&mixer.frames);
    const S_OutSdlConfig big = {.device = "auto", .channels = 8, .spatial = S_OUT_SPATIAL_SURROUND};
    check(S_OutSdlOpen(&device, 48000, &big, pull, &mixer) == MOTECH_OK && S_OutSdlChannels(device) == 8 &&
              pulled_past(&mixer, before),
          "a 7.1 stream with surround opens");
    S_OutSdlClose(device);

    /* Refusals open nothing and name the cause. */
    device = nullptr;
    const S_OutSdlConfig missing = {.device = "No Such Device", .channels = 0, .spatial = S_OUT_SPATIAL_OFF};
    check(S_OutSdlOpen(&device, 48000, &missing, pull, &mixer) == MOTECH_ERR_IO && !device, "a missing device is refused");
    check(strstr(S_OutSdlError(), "no playback device is named No Such Device") != nullptr,
          "the refusal names the device");
    const S_OutSdlConfig wide_hrtf = {.device = "auto", .channels = 6, .spatial = S_OUT_SPATIAL_HRTF};
    check(S_OutSdlOpen(&device, 48000, &wide_hrtf, pull, &mixer) == MOTECH_ERR_IO && !device,
          "hrtf on a 5.1 device is refused");
    check(strstr(S_OutSdlError(), "hrtf needs a stereo device") != nullptr, "the refusal says hrtf needs stereo");
    const S_OutSdlConfig narrow_surround = {.device = "auto", .channels = 2, .spatial = S_OUT_SPATIAL_SURROUND};
    check(S_OutSdlOpen(&device, 48000, &narrow_surround, pull, &mixer) == MOTECH_ERR_IO && !device,
          "surround on a stereo device is refused");
    check(strstr(S_OutSdlError(), "surround needs a 5.1 or 7.1 device") != nullptr,
          "the refusal says surround needs 5.1 or 7.1");
    check(S_OutSdlOpen(&device, 48000, nullptr, pull, &mixer) == MOTECH_ERR_INVALID, "no config is invalid");
    const S_OutSdlConfig odd = {.device = "auto", .channels = 3, .spatial = 9};
    check(S_OutSdlOpen(&device, 48000, &odd, pull, &mixer) == MOTECH_ERR_INVALID, "an unknown spatial mode is invalid");
    check(S_OutSdlOpen(&device, 0, &first, pull, &mixer) == MOTECH_ERR_INVALID, "a zero rate is invalid");

    /* After the refusals the first layout still opens: nothing was left behind. */
    before = atomic_load(&mixer.frames);
    check(S_OutSdlOpen(&device, 48000, &first, pull, &mixer) == MOTECH_OK && pulled_past(&mixer, before),
          "the stream opens again after the refusals");
    S_OutSdlClose(device);
    return 0;
}
