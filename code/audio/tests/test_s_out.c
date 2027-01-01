/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The SDL3 playback stream reconfigured live on the dummy audio driver: the device reopens with a layout and a spatial
 * mode over the same pull context, so what the pull holds (the mixer, its music and volumes) is untouched, and a layout
 * or mode the device does not suit is refused with its cause and opens nothing. The disk audio driver shows that what a
 * device is handed has no hole and that headphones leave the music on its side. Both drivers run unpaced, so no check
 * waits on real playback time. */
#include "audio/s_out_sdl.h"
#include "motech/status.h"
#include "../../../tests/test_text.h"

#include <SDL3/SDL.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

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
    _Atomic uint64_t awaited; /* the frame count the test waits to see passed */
    SDL_Semaphore *passed;    /* signalled by every pull past the awaited count */
    SDL_Semaphore *held;      /* set on a disk run: the first pull past the awaited count waits here for good */
    bool music_alone;         /* the game bus is silent and the music plays on the left */
    int music_position;
    float volume;
} Mixer;

static int pull(void *self, const S_Buses *out, size_t frames) {
    Mixer *mixer = self;
    const float left = 2000.0f / 32768.0f;
    const float right = 1000.0f / 32768.0f;
    for (size_t i = 0; i < frames; ++i) {
        out->game[2 * i] = mixer->music_alone ? 0.0f : left;
        out->game[2 * i + 1] = mixer->music_alone ? 0.0f : right;
        out->music[2 * i] = mixer->music_alone ? left : 0.0f;
        out->music[2 * i + 1] = 0.0f;
    }
    if (atomic_fetch_add(&mixer->frames, frames) + frames > atomic_load(&mixer->awaited)) {
        SDL_SignalSemaphore(mixer->passed);
        /* the drivers run unpaced: once the test has what it waits for, the disk run stops its device thread so the
         * file stays small, and the others give up their turn so the close gets the device lock */
        if (mixer->held)
            SDL_WaitSemaphore(mixer->held);
        SDL_Delay(0);
    }
    return (int)frames;
}

/**
 * Waits until the stream has pulled more frames than before, giving up after two seconds without a pull.
 *
 * @param mixer The pull context.
 * @param before The frame count to pass.
 * @return True when the stream pulled.
 */
static bool pulled_past(Mixer *mixer, uint64_t before) {
    atomic_store(&mixer->awaited, before);
    while (atomic_load(&mixer->frames) <= before)
        if (!SDL_WaitSemaphoreTimeout(mixer->passed, 2000))
            return false;
    return true;
}

/**
 * Plays a constant sound at the mixer's rate through SDL's disk driver and reads back what the device was handed. The file is
 * read while the device still plays and the device is left open for the process exit to take: SDL sleeps two device blocks of
 * real time on every close, up to 46 ms. Closing is checked on the dummy driver.
 *
 * @param name The name of the run, for its file.
 * @param block The frames the device asks for at a time.
 * @param config The layout and the spatial audio.
 * @param music_alone True for a silent game bus.
 * @param frames Receives the frame count.
 * @return The stereo samples, which SDL_free takes.
 */
static int16_t *disk_run(const char *name, const char *block, const S_OutSdlConfig *config, bool music_alone,
                         size_t *frames) {
    char path[64];
    Test_Text(path, sizeof path, "s_test_out_%s.raw", name);
    (void)SDL_setenv_unsafe("SDL_AUDIODRIVER", "disk", 1);
    SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, path);
    SDL_SetHint(SDL_HINT_AUDIO_DISK_TIMESCALE, "0");
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, block);
    /* twice the frames read back: what was pulled and not yet written stays far under the second half */
    static Mixer mixer; /* the device thread still holds it after the return */
    mixer = (Mixer){.awaited = 80000,
                    .passed = SDL_CreateSemaphore(0),
                    .held = SDL_CreateSemaphore(0),
                    .music_alone = music_alone};
    check(mixer.passed && mixer.held, "the disk run has its semaphores");
    S_OutSdl *device = nullptr;
    check(S_OutSdlOpen(&device, 22050, config, pull, &mixer) == MOTECH_OK && device, "the disk stream opens");
    check(pulled_past(&mixer, 80000), "the disk stream pulls four seconds");
    size_t bytes = 0;
    int16_t *samples = SDL_LoadFile(path, &bytes);
    check(samples && bytes > (size_t)40000 * 4, "the device wrote its sound");
    (void)SDL_RemovePath(path);
    *frames = bytes / 4;
    return samples;
}

/**
 * Checks that no sample is silent after the first sound. SDL mixes silence into every frame the stream comes up short.
 *
 * @param block The frames the device asks for at a time.
 */
static void check_no_hole(const char *block) {
    const S_OutSdlConfig stereo = {.device = "auto", .channels = 2};
    size_t frames = 0;
    int16_t *samples = disk_run(block, block, &stereo, false, &frames);
    size_t first = 0, holes = 0;
    while (first < frames && samples[2 * first] < 1900)
        ++first;
    for (size_t i = first; i < frames; ++i)
        holes += samples[2 * i] < 1900 || samples[2 * i + 1] < 900;
    /* the device writes whole blocks of silence until the stream is resumed, the stream's own lead in is what is left */
    const size_t device_block = (size_t)strtoul(block, nullptr, 10);
    check(device_block > 0, "the block size is a number");
    const size_t lead = first % device_block;
    if (first == frames || lead > 64 || holes)
        (void)fprintf(stderr, "block %s: sound from frame %zu, %zu of %zu frames silent after it\n", block, first, holes, frames);
    check(first < frames && lead <= 64 && holes == 0, "the device never runs short of sound");
    SDL_free(samples);
}

/** Plays music on the left through the headphone stage: the device gets it at its own level and nothing on the right. */
static void check_music_apart(void) {
    const S_OutSdlConfig headphones = {.device = "auto", .channels = 2, .spatial = true};
    size_t frames = 0, heard = 0, crossed = 0;
    int16_t *samples = disk_run("music", "512", &headphones, true, &frames);
    /* the device writes silence until the stream is resumed, for as long as a busy machine takes, so count from the sound */
    size_t first = 0;
    while (first < frames && samples[2 * first] == 0)
        ++first;
    for (size_t i = 0; i < frames; ++i) {
        heard += samples[2 * i] == 2000;
        crossed += samples[2 * i + 1] != 0;
    }
    const size_t sounding = frames - first;
    if (heard <= sounding / 2 || crossed)
        (void)fprintf(stderr, "of %zu frames %zu sounding, %zu at full level, %zu crossed over\n", frames, sounding, heard,
                      crossed);
    check(heard > sounding / 2, "headphones keep the level of the music");
    check(crossed == 0, "headphones cross no music over");
    SDL_free(samples);
}

/* A block size as the argument runs the disk driver with it, and "music" runs the music check. SDL holds one driver at a
 * time, so each is a CTest entry of its own. */
int main(int argc, char **argv) {
#ifdef __linux__
    /* an unpaced driver still sleeps 0 ms a block, which Linux rounds up by the timer slack, 50 us unless set: the device
     * threads started later take this one's */
    (void)prctl(PR_SET_TIMERSLACK, 1UL, 0UL, 0UL, 0UL);
#endif
    if (argc == 2) {
        if (strcmp(argv[1], "music") == 0)
            check_music_apart();
        else
            check_no_hole(argv[1]);
        _Exit(0); /* the device still plays: nothing is torn down under its thread */
    }
    SDL_Semaphore *passed = SDL_CreateSemaphore(0);
    check(passed, "the test has its semaphore");
    (void)SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
    SDL_SetHint(SDL_HINT_AUDIO_DUMMY_TIMESCALE, "0");
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "32"); /* a block under 1 ms: a close sleeps two of them */
    Mixer mixer = {.passed = passed, .music_position = 4242, .volume = 0.8f};
    S_OutSdl *device = nullptr;
    const S_OutSdlConfig first = {.device = "auto", .channels = 0};
    check(S_OutSdlOpen(&device, 48000, &first, pull, &mixer) == MOTECH_OK && device, "the default stream opens");
    check(pulled_past(&mixer, 0), "the device pulls the mixer");
    char names[4][S_OUT_DEVICE_NAME] = {""};
    const int named = S_OutSdlDevices(names, 4);
    check(named >= 1 && named <= 4 && names[0][0], "the open audio names its playback devices");
    check(S_OutSdlDevices(names, 0) == 0, "no room takes no name");
    check(S_OutSdlDevices(nullptr, 4) == 0, "no list takes no name");
    S_OutSdlClose(device);
    check(S_OutSdlDevices(names, 4) == 0, "closed audio names no device");
    const S_OutSdlConfig by_name = {.device = names[0], .channels = 0};
    check(S_OutSdlOpen(&device, 48000, &by_name, pull, &mixer) == MOTECH_OK && device, "a listed name opens its device");
    S_OutSdlClose(device);

    /* Reopen with a stereo crossfeed over the same mixer. */
    uint64_t before = atomic_load(&mixer.frames);
    const S_OutSdlConfig headphones = {.device = "auto", .channels = 2, .spatial = true};
    check(S_OutSdlOpen(&device, 48000, &headphones, pull, &mixer) == MOTECH_OK,
          "a stereo stream with spatial audio opens");
    check(S_OutSdlNativeChannels(device) >= 1, "the device reports its own channels");
    check(S_OutSdlSetGain(device, 0.0f) == MOTECH_OK, "the stream mutes");
    check(S_OutSdlSetGain(nullptr, 0.0f) == MOTECH_ERR_INVALID, "no stream no gain");
    check(pulled_past(&mixer, before), "the new stream pulls the same mixer");
    check(mixer.music_position == 4242 && mixer.volume == 0.8f, "the music position and the volume are untouched");
    S_OutSdlClose(device);

    /* And a 5.1 surround stream. */
    before = atomic_load(&mixer.frames);
    const S_OutSdlConfig surround = {.device = "auto", .channels = 6, .spatial = true};
    check(S_OutSdlOpen(&device, 48000, &surround, pull, &mixer) == MOTECH_OK,
          "a 5.1 stream with surround opens");
    check(pulled_past(&mixer, before), "the 5.1 stream pulls the same mixer");
    check(S_OutSdlStatus(device) == MOTECH_OK, "the pull keeps feeding");
    S_OutSdlClose(device);

    before = atomic_load(&mixer.frames);
    const S_OutSdlConfig big = {.device = "auto", .channels = 8, .spatial = true};
    check(S_OutSdlOpen(&device, 48000, &big, pull, &mixer) == MOTECH_OK &&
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
    check(S_OutSdlOpen(&device, 48000, &headphones, pull, &mixer) == MOTECH_OK &&
              pulled_past(&mixer, before),
          "headphones with spatial audio play on a 5.1 device");
    S_OutSdlClose(device);
    S_OutSdlClose(wide);
    device = nullptr;
    check(S_OutSdlOpen(&device, 48000, nullptr, pull, &mixer) == MOTECH_ERR_INVALID, "no config is invalid");
    const S_OutSdlConfig odd = {.device = "auto", .channels = 9};
    check(S_OutSdlOpen(&device, 48000, &odd, pull, &mixer) == MOTECH_ERR_INVALID, "too many channels are invalid");
    const S_OutSdlConfig quad = {.device = "auto", .channels = 4};
    check(S_OutSdlOpen(&device, 48000, &quad, pull, &mixer) == MOTECH_ERR_INVALID && !device,
          "a layout that is not offered is invalid");
    check(S_OutSdlOpen(&device, 0, &first, pull, &mixer) == MOTECH_ERR_INVALID, "a zero rate is invalid");
    check(S_OutSdlOpen(&device, UINT32_MAX, &first, pull, &mixer) == MOTECH_ERR_INVALID, "a rate past int is invalid");

    /* After the refusals the first layout still opens: nothing was left behind. */
    before = atomic_load(&mixer.frames);
    check(S_OutSdlOpen(&device, 48000, &first, pull, &mixer) == MOTECH_OK && pulled_past(&mixer, before),
          "the stream opens again after the refusals");
    S_OutSdlClose(device);
    SDL_DestroySemaphore(passed);
    return 0;
}
