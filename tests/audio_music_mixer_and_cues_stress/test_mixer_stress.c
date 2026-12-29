/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Stress test of the mixer, the effect bus and the command ring: hostile input, voice churn
 * and numeric edges.
 */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>

#include "audio/tests/test_mixer.h"
#include "audio/s_mixer.h"
#include "audio/s_reverb.h"
#include "audio/s_thread.h"
#include "check.h"
#include "motech/cvar.h"
#include "motech/status.h"

constexpr uint32_t RATE = 8000;
constexpr size_t BLOCK = 512;

static int16_t tone[4096]; /* a steady level, so what a voice adds is easy to read */
static const MoTechCvar full = {.value = 1.0f};

/**
 * Draws the next number of a fixed stream, so every run churns the same way.
 *
 * @param state The stream state, not 0.
 * @return The number.
 */
static uint32_t draw(uint32_t *state) {
    *state ^= *state << 13u;
    *state ^= *state >> 17u;
    *state ^= *state << 5u;
    return *state;
}

/**
 * Mixes a block and gives the largest magnitude in it.
 *
 * @param m The mixer.
 * @param frames The frame count, at most BLOCK.
 * @return The peak of both channels.
 */
static int peak(S_Mixer *m, size_t frames) {
    int16_t out[2 * BLOCK];
    CHECK(S_MixerMix(m, out, frames) == (int)frames);
    int top = 0;
    for (size_t i = 0; i < 2 * frames; i++)
        top = abs(out[i]) > top ? abs(out[i]) : top;
    return top;
}

/**
 * Makes a mixer at full volume.
 *
 * @return The mixer, never null.
 */
static S_Mixer *make(void) {
    S_Mixer *m = test_mixer(RATE, &full, &full);
    if (!m)
        abort();
    return m;
}

/**
 * Checks that every call refuses null pointers, stale ids and ids no mixer hands out.
 */
static void check_null_and_ids(void) {
    const MoTechPcm pcm = {tone, 64, 1, RATE};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    int16_t out[4];
    CHECK(test_mixer(RATE, nullptr, &full) == nullptr);
    CHECK(test_mixer(RATE, &full, nullptr) == nullptr);
    CHECK(test_mixer(1, &full, &full) == nullptr);
    CHECK(test_mixer(UINT32_MAX, &full, &full) == nullptr);
    S_MixerDestroy(nullptr);
    CHECK(S_MixerPlay(nullptr, &desc) == MOTECH_ERR_INVALID);
    CHECK(S_MixerStart(nullptr, &desc, &(S_VoiceStart){.loop_start = 0, .loop_end = 64, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_MixerStop(nullptr, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerRelease(nullptr, 1, 0) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetEffect(nullptr, 0.0f) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetGain(nullptr, 1, 0.0f) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetPan(nullptr, 1, 0.0f) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetPitch(nullptr, 1, 1.0f) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMusicFade(nullptr, 0.0f, 0) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMusicPlay(nullptr, nullptr, 1.0f, false, 0) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMusicStop(nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(nullptr, out, 2) == MOTECH_ERR_INVALID);
    CHECK(!S_MixerVoiceActive(nullptr, 1));
    CHECK(S_MixerActiveVoices(nullptr) == 0);

    S_Mixer *m = make();
    CHECK(S_MixerPlay(m, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(m, nullptr, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(m, nullptr, 0) == 0);
    CHECK(S_MixerMix(m, out, (size_t)INT_MAX + 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(m, out, SIZE_MAX) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMusicPlay(m, nullptr, 1.0f, false, 0) == MOTECH_ERR_INVALID);
    static const int ids[] = {INT_MIN, -1, 0, 1, 2, INT_MAX};
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        CHECK(!S_MixerVoiceActive(m, ids[i]));
        CHECK(S_MixerStop(m, ids[i]) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_MixerRelease(m, ids[i], 0) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_MixerSetGain(m, ids[i], 1.0f) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_MixerSetPan(m, ids[i], 0.0f) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_MixerSetPitch(m, ids[i], 1.0f) == MOTECH_ERR_NOT_FOUND);
    }
    S_MixerDestroy(m);
}

/**
 * Checks that a malformed sound or description is refused and takes no voice.
 */
static void check_hostile_descriptions(void) {
    const MoTechPcm good = {tone, 64, 1, RATE};
    const MoTechPcm bad[] = {
        {nullptr, 64, 1, RATE},       {tone, 0, 1, RATE},  {tone, (size_t)1 << 30u, 1, RATE},
        {tone, SIZE_MAX, 1, RATE},    {tone, 64, 0, RATE}, {tone, 64, 3, RATE},
        {tone, 64, UINT32_MAX, RATE}, {tone, 64, 1, 0},    {tone, 64, 1, 4 * 192000 + 1},
        {tone, 64, 1, UINT32_MAX},
    };
    S_Mixer *m = make();
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        const MoTechPlayDesc desc = {.pcm = &bad[i], .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
        CHECK(S_MixerPlay(m, &desc) == MOTECH_ERR_INVALID);
    }
    static const float junk[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof junk / sizeof junk[0]; i++) {
        const MoTechPlayDesc gain = {.pcm = &good, .audio_class = MOTECH_AUDIO_SFX, .gain = junk[i], .loop = true};
        const MoTechPlayDesc pan = {.pcm = &good, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .pan = junk[i], .loop = true};
        CHECK(S_MixerPlay(m, &gain) == MOTECH_ERR_INVALID);
        CHECK(S_MixerPlay(m, &pan) == MOTECH_ERR_INVALID);
    }
    const MoTechPlayDesc class_over = {.pcm = &good, .audio_class = MOTECH_AUDIO_UI + 1, .gain = 1.0f, .loop = true};
    const MoTechPlayDesc class_max = {.pcm = &good, .audio_class = UINT32_MAX, .gain = 1.0f, .loop = true};
    const MoTechPlayDesc no_pcm = {.pcm = nullptr, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    CHECK(S_MixerPlay(m, &class_over) == MOTECH_ERR_INVALID);
    CHECK(S_MixerPlay(m, &class_max) == MOTECH_ERR_INVALID);
    CHECK(S_MixerPlay(m, &no_pcm) == MOTECH_ERR_INVALID);
    const MoTechPlayDesc loop = {.pcm = &good, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    static const uint32_t ranges[][2] = {{0, 0},  {64, 64},        {5, 4},
                                         {0, 65}, {0, UINT32_MAX}, {UINT32_MAX, 0}};
    for (size_t i = 0; i < sizeof ranges / sizeof ranges[0]; i++)
        CHECK(S_MixerStart(m, &loop, &(S_VoiceStart){.loop_start = ranges[i][0], .loop_end = ranges[i][1], .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_MixerActiveVoices(m) == 0);
    /* a one shot ignores its loop range */
    const MoTechPlayDesc once = {.pcm = &good, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    CHECK(S_MixerStart(m, &once, &(S_VoiceStart){.loop_start = UINT32_MAX, .loop_end = 0, .pitch = 1.0f}) > 0);
    CHECK(peak(m, 128) == 8000);
    CHECK(S_MixerActiveVoices(m) == 0);
    S_MixerDestroy(m);
}

/**
 * Checks that gain, pan and effect controls far outside their range are held inside it.
 */
static void check_gain_and_pan(void) {
    const MoTechPcm pcm = {tone, 64, 1, RATE};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = FLT_MAX, .pan = -FLT_MAX, .loop = true};
    S_Mixer *m = make();
    const int voice = S_MixerPlay(m, &desc);
    CHECK(voice > 0);
    int16_t out[2 * 128];
    CHECK(S_MixerMix(m, out, 128) == 128);
    CHECK(out[254] == 8000 && out[255] == 0);
    CHECK(S_MixerSetPan(m, voice, FLT_MAX) == MOTECH_OK);
    CHECK(S_MixerMix(m, out, 128) == 128);
    CHECK(out[254] == 0 && out[255] == 8000);
    CHECK(S_MixerSetPan(m, voice, FLT_TRUE_MIN) == MOTECH_OK);
    static const float silent[] = {0.0f, -0.0f, -1.0f, -FLT_MAX};
    for (size_t i = 0; i < sizeof silent / sizeof silent[0]; i++) {
        CHECK(S_MixerSetGain(m, voice, 1.0f) == MOTECH_OK);
        CHECK(peak(m, 128) > 0);
        CHECK(S_MixerSetGain(m, voice, silent[i]) == MOTECH_OK);
        CHECK(peak(m, 128) == 0);
    }
    CHECK(S_MixerSetGain(m, voice, FLT_TRUE_MIN) == MOTECH_OK);
    CHECK(peak(m, 128) == 0);
    CHECK(S_MixerSetGain(m, voice, NAN) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetGain(m, voice, INFINITY) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetPan(m, voice, -INFINITY) == MOTECH_ERR_INVALID);
    static const float bad_mix[] = {NAN, INFINITY, -FLT_TRUE_MIN, 1.0001f, -1.0f, FLT_MAX};
    for (size_t i = 0; i < sizeof bad_mix / sizeof bad_mix[0]; i++)
        CHECK(S_MixerSetEffect(m, bad_mix[i]) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetGain(m, voice, 1.0f) == MOTECH_OK);
    CHECK(S_MixerSetEffect(m, 1.0f) == MOTECH_OK);
    for (int i = 0; i < 200; i++)
        CHECK(peak(m, BLOCK) <= 32767);
    CHECK(S_MixerSetEffect(m, FLT_TRUE_MIN) == MOTECH_OK);
    CHECK(S_MixerStop(m, voice) == MOTECH_OK);
    S_MixerDestroy(m);
}

/**
 * Checks that volume cvars no console should hold still give a bounded mix.
 */
static void check_hostile_volume(void) {
    static const float values[] = {NAN,  INFINITY,     -INFINITY, -1.0f,
                                   0.0f, FLT_TRUE_MIN, 1.0f,      FLT_MAX};
    const MoTechPcm pcm = {tone, 64, 1, RATE};
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        const MoTechCvar volume = {.value = values[i]};
        for (uint32_t audio_class = MOTECH_AUDIO_SFX; audio_class <= MOTECH_AUDIO_MUSIC;
             audio_class++) {
            const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = audio_class, .gain = 1.0f, .loop = true};
            S_Mixer *m = test_mixer(RATE, &volume, &volume);
            CHECK(m != nullptr && S_MixerPlay(m, &desc) > 0);
            const int top = peak(m, 128);
            CHECK(top <= 8000);
            if (!(values[i] > 0.0f))
                CHECK(top == 0);
            S_MixerDestroy(m);
        }
    }
}

/**
 * Checks that a full house of the loudest voices saturates without wrapping, refuses one more and
 * refills.
 */
static void check_polyphony(void) {
    static int16_t loud[64];
    static int16_t low[64];
    for (size_t i = 0; i < 64; i++) {
        loud[i] = INT16_MAX;
        low[i] = INT16_MIN;
    }
    const MoTechPcm up = {loud, 64, 1, RATE};
    const MoTechPcm down = {low, 64, 1, RATE};
    const MoTechPcm *both[] = {&up, &down};
    S_Mixer *m = make();
    for (size_t round = 0; round < 40; round++) {
        const MoTechPlayDesc desc = {.pcm = both[round % 2], .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
        int ids[MOTECH_AUDIO_MAX_VOICES];
        for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++) {
            ids[i] = S_MixerPlay(m, &desc);
            CHECK(ids[i] > 0);
        }
        MoTechPlayDesc fainter = desc;
        fainter.gain = 0.5f;
        CHECK(S_MixerPlay(m, &fainter) == MOTECH_ERR_FULL);
        CHECK(S_MixerActiveVoices(m) == MOTECH_AUDIO_MAX_VOICES);
        int16_t out[2 * 128];
        CHECK(S_MixerMix(m, out, 128) == 128);
        for (size_t i = 0; i < sizeof out / sizeof out[0]; i++)
            CHECK(round % 2 ? out[i] < -20000 : out[i] > 20000);
        for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++)
            CHECK(S_MixerStop(m, ids[i]) == MOTECH_OK);
        CHECK(S_MixerActiveVoices(m) == 0);
        (void)peak(m, 40); /* the fade of a stop, 5 ms */
        CHECK(peak(m, 1) == 0 && !S_MixerBorrows(m));
    }
    S_MixerDestroy(m);
}

/**
 * Checks that starting and stopping with no mix fills the ring, and a full ring leaks no voice and
 * drops no live one.
 */
static void check_ring_full(void) {
    const MoTechPcm pcm = {tone, 64, 1, RATE};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    S_Mixer *m = make();
    for (size_t i = 0; i < S_COMMAND_RING_DEFAULT / 2; i++) {
        const int id = S_MixerPlay(m, &desc);
        CHECK(id > 0);
        CHECK(S_MixerStop(m, id) == MOTECH_OK);
    }
    for (int i = 0; i < 1000; i++)
        CHECK(S_MixerPlay(m, &desc) == MOTECH_ERR_FULL);
    CHECK(S_MixerActiveVoices(m) == 0);
    CHECK(S_MixerSetEffect(m, 0.5f) == MOTECH_ERR_FULL);
    CHECK(S_MixerMusicStop(m) == MOTECH_ERR_FULL);
    CHECK(S_MixerMusicFade(m, 0.5f, 1) == MOTECH_ERR_NOT_FOUND); /* no song asks for a place in it */
    CHECK(peak(m, BLOCK) == 0);

    const int held = S_MixerPlay(m, &desc);
    CHECK(held > 0);
    size_t posted = 1;
    while (S_MixerSetGain(m, held, 1.0f) == MOTECH_OK)
        posted++;
    CHECK(posted == S_COMMAND_RING_DEFAULT);
    CHECK(S_MixerStop(m, held) == MOTECH_ERR_FULL);
    CHECK(S_MixerRelease(m, held, 0) == MOTECH_ERR_FULL);
    CHECK(S_MixerSetPan(m, held, 0.0f) == MOTECH_ERR_FULL);
    CHECK(S_MixerSetPitch(m, held, 1.0f) == MOTECH_ERR_FULL);
    CHECK(S_MixerVoiceActive(m, held));
    CHECK(peak(m, 128) == 8000);
    CHECK(S_MixerStop(m, held) == MOTECH_OK);
    (void)peak(m, 40);
    CHECK(peak(m, 128) == 0);
    S_MixerDestroy(m);
}

/**
 * Checks that one shots recorded at odd rates end on the frame their length gives.
 */
static void check_odd_rates(void) {
    static const uint32_t rates[] = {1, 37, 984, 7999, RATE, 192000, 4 * 192000};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        const MoTechPcm pcm = {tone, 2, 1, rates[i]};
        const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
        const uint64_t step = ((uint64_t)rates[i] << 32u) / RATE;
        size_t frames = (size_t)((((uint64_t)2 << 32u) + step - 1) / step);
        S_Mixer *m = make();
        const int id = S_MixerPlay(m, &desc);
        CHECK(id > 0);
        while (frames > 1) {
            const size_t n = frames - 1 < BLOCK ? frames - 1 : BLOCK;
            (void)peak(m, n);
            frames -= n;
        }
        CHECK(S_MixerVoiceActive(m, id));
        (void)peak(m, 1);
        CHECK(!S_MixerVoiceActive(m, id));
        S_MixerDestroy(m);
    }
}

/**
 * Checks that pitches from the smallest subnormal to the largest float keep every read inside loops
 * of one frame and of the last frames, mono and stereo.
 */
static void check_pitch_extremes(void) {
    static const float pitches[] = {FLT_TRUE_MIN, FLT_MIN,  1e-9f, 0.37f,  1.0f,
                                    63.5f,        65536.0f, 1e30f, FLT_MAX};
    static const uint32_t ranges[][2] = {{0, 1}, {6, 7}, {0, 7}, {5, 7}};
    /* heap sounds of the exact size, so a read past the end is caught by the sanitizer */
    for (uint32_t channels = 1; channels <= 2; channels++) {
        const size_t samples = (size_t)7 * channels;
        int16_t *data = calloc(samples, sizeof *data);
        CHECK(data != nullptr);
        for (size_t i = 0; i < samples; i++)
            data[i] = i % 2 ? INT16_MIN : INT16_MAX;
        const MoTechPcm pcm = {data, 7, channels, RATE};
        for (size_t r = 0; r < sizeof ranges / sizeof ranges[0]; r++) {
            for (size_t p = 0; p < sizeof pitches / sizeof pitches[0]; p++) {
                const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
                const MoTechPlayDesc once = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
                S_Mixer *m = make();
                const int held = S_MixerStart(m, &desc, &(S_VoiceStart){.loop_start = ranges[r][0], .loop_end = ranges[r][1], .pitch = 1.0f});
                const int shot = S_MixerPlay(m, &once);
                CHECK(held > 0 && shot > 0);
                CHECK(S_MixerSetPitch(m, held, pitches[p]) == MOTECH_OK);
                CHECK(S_MixerSetPitch(m, shot, pitches[p]) == MOTECH_OK);
                for (int k = 0; k < 4; k++)
                    (void)peak(m, BLOCK);
                CHECK(S_MixerVoiceActive(m, held));
                CHECK(S_MixerStop(m, held) == MOTECH_OK);
                S_MixerDestroy(m);
            }
        }
        free(data);
    }
    S_Mixer *m = make();
    const MoTechPcm pcm = {tone, 64, 1, RATE};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    const int id = S_MixerPlay(m, &desc);
    static const float refused[] = {0.0f, -0.0f, -FLT_TRUE_MIN, -1.0f, NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; i++)
        CHECK(S_MixerSetPitch(m, id, refused[i]) == MOTECH_ERR_INVALID);
    S_MixerDestroy(m);
}

/**
 * Checks release timing, stale ids after a slot is reused and the restart guard of one shots.
 */
static void check_release_and_restart(void) {
    const MoTechPcm pcm = {tone, 4096, 1, RATE};
    const MoTechPlayDesc loop = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    const MoTechPlayDesc once = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    S_Mixer *m = make();
    const int first = S_MixerPlay(m, &loop);
    CHECK(S_MixerRelease(m, first, 0) == MOTECH_OK);
    (void)peak(m, 39); /* a release lasts 1/200 second, 40 frames */
    CHECK(S_MixerVoiceActive(m, first));
    CHECK(S_MixerRelease(m, first, 0) ==
          MOTECH_OK); /* a second release does not start the fall again */
    (void)peak(m, 1);
    CHECK(!S_MixerVoiceActive(m, first));
    const int second = S_MixerPlay(m, &loop);
    CHECK(second > first);
    CHECK(S_MixerStop(m, first) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MixerVoiceActive(m, second));
    CHECK(S_MixerStop(m, second) == MOTECH_OK);
    CHECK(S_MixerStop(m, second) == MOTECH_ERR_NOT_FOUND);

    /* the guard refuses the same one shot for 60 ms, 480 frames */
    (void)peak(m, 1);
    const int shot = S_MixerPlay(m, &once);
    (void)peak(m, 1);
    const int again = S_MixerPlay(m, &once);
    CHECK(shot > 0 && again > shot);
    (void)peak(m, 1);
    CHECK(S_MixerVoiceActive(m, shot) && !S_MixerVoiceActive(m, again));
    (void)peak(m, 478);
    const int later = S_MixerPlay(m, &once);
    (void)peak(m, 1);
    CHECK(S_MixerVoiceActive(m, later));
    S_MixerDestroy(m);

    /* the guard remembers 64 starts: one more pushes the oldest out */
    MoTechPcm many[65];
    m = make();
    for (size_t i = 0; i < 65; i++) {
        many[i] = pcm;
        const MoTechPlayDesc desc = {.pcm = &many[i], .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
        CHECK(S_MixerPlay(m, &desc) > 0);
    }
    (void)peak(m, 1);
    CHECK(S_MixerActiveVoices(m) == MOTECH_AUDIO_MAX_VOICES);
    const MoTechPlayDesc oldest = {.pcm = &many[0], .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    const MoTechPlayDesc newest = {.pcm = &many[64], .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    const int forgotten = S_MixerPlay(m, &oldest);
    const int remembered = S_MixerPlay(m, &newest);
    (void)peak(m, 1);
    CHECK(S_MixerVoiceActive(m, forgotten) && !S_MixerVoiceActive(m, remembered));
    S_MixerDestroy(m);
}

/**
 * Churns starts, stops, releases and control changes at random and holds the voice count to a model
 * of it.
 */
static void check_random_churn(void) {
    static const float wild[] = {-FLT_MAX, -2.0f, -0.0f,   FLT_TRUE_MIN, 0.5f,
                                 1.0f,     3.0f,  FLT_MAX, NAN,          INFINITY};
    static const size_t pulls[] = {0, 1, 37, 127, 128, 129, BLOCK};
    const MoTechPcm pcm = {tone, 37, 1, 984};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    uint32_t rng = 0x2545f491u;
    S_Mixer *m = make();
    int live[MOTECH_AUDIO_MAX_VOICES];
    float level[MOTECH_AUDIO_MAX_VOICES]; /* the gain of each live voice, as it is held */
    size_t count = 0;
    for (int op = 0; op < 20000; op++) {
        const uint32_t pick = draw(&rng) % 8;
        const float value = wild[draw(&rng) % (sizeof wild / sizeof wild[0])];
        const size_t at = count ? draw(&rng) % count : 0;
        if (pick <= 1) {
            const int id = S_MixerPlay(m, &desc);
            CHECK(id > 0);
            size_t to = count;
            if (count == MOTECH_AUDIO_MAX_VOICES) {
                /* the new voice is as loud as any: the quietest gives way, the oldest of equal ones */
                to = 0;
                for (size_t i = 1; i < count; i++)
                    if (level[i] < level[to] || (level[i] == level[to] && live[i] < live[to]))
                        to = i;
                CHECK(!S_MixerVoiceActive(m, live[to]));
            } else {
                count++;
            }
            live[to] = id;
            level[to] = 1.0f;
        } else if (pick == 2 && count) {
            CHECK(S_MixerStop(m, live[at]) == MOTECH_OK);
            CHECK(S_MixerStop(m, live[at]) == MOTECH_ERR_NOT_FOUND);
            live[at] = live[--count];
            level[at] = level[count];
        } else if (pick == 3 && count) {
            CHECK(S_MixerRelease(m, live[at], 0) == MOTECH_OK);
            (void)peak(m, 40);
            CHECK(!S_MixerVoiceActive(m, live[at]));
            live[at] = live[--count];
            level[at] = level[count];
        } else if (pick == 4 && count) {
            CHECK(S_MixerSetGain(m, live[at], value) ==
                  (isfinite(value) ? MOTECH_OK : MOTECH_ERR_INVALID));
            if (isfinite(value))
                level[at] = fminf(fmaxf(value, 0.0f), 1.0f);
        } else if (pick == 5 && count) {
            CHECK(S_MixerSetPan(m, live[at], value) ==
                  (isfinite(value) ? MOTECH_OK : MOTECH_ERR_INVALID));
        } else if (pick == 6 && count) {
            const bool ok = isfinite(value) && value > 0.0f;
            CHECK(S_MixerSetPitch(m, live[at], value) == (ok ? MOTECH_OK : MOTECH_ERR_INVALID));
        } else {
            (void)peak(m, pulls[draw(&rng) % (sizeof pulls / sizeof pulls[0])]);
        }
        /* a mix now and then keeps the ring from filling */
        if (op % 64 == 63)
            (void)peak(m, 1);
        CHECK(S_MixerActiveVoices(m) == count);
    }
    S_MixerDestroy(m);
}

/**
 * Checks the effect bus: the split keeps the power, an impulse dies away and subnormal input stays
 * silent.
 */
static void check_reverb(void) {
    static const unsigned effects[] = {0, 1, 63, 126, 127, 128, UINT_MAX};
    for (size_t i = 0; i < sizeof effects / sizeof effects[0]; i++) {
        float dry = NAN;
        float wet = NAN;
        S_ReverbSplit(effects[i], &dry, &wet);
        CHECK(dry >= 0.0f && dry <= 1.0f && wet >= 0.0f && wet <= 1.0f);
        CHECK(fabsf(dry * dry + wet * wet - 1.0f) < 1e-5f);
    }
    static const uint32_t rates[] = {8000, 8001, 11025, 22050, 44100, 48000, 96000, 191999, 192000};
    S_ReverbDestroy(nullptr);
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        S_Reverb *r = S_ReverbCreate(rates[i]);
        CHECK(r != nullptr);
        for (uint32_t f = 0; f < 4 * rates[i]; f++)
            CHECK(fabsf(S_ReverbSample(r, FLT_TRUE_MIN)) < 1e-6f);
        (void)S_ReverbSample(r, 32767.0f);
        float late = 0.0f;
        for (uint32_t f = 0; f < 10 * rates[i]; f++) {
            const float wet = S_ReverbSample(r, 0.0f);
            CHECK(isfinite(wet) && fabsf(wet) < 65536.0f);
            if (f >= 9 * rates[i] && fabsf(wet) > late)
                late = fabsf(wet);
        }
        CHECK(late < 1.0f);
        S_ReverbDestroy(r);
    }
}

/**
 * Checks that the ring keeps its order over many wraps and refuses a record that does not fit.
 */
static void check_ring_wrap(void) {
    S_CommandRing ring;
    CHECK(S_CommandRingInit(&ring, 3) == MOTECH_OK);
    uint32_t in = 0;
    uint32_t out = 0;
    uint32_t rng = 984;
    S_Command command = {0};
    for (int op = 0; op < 20000; op++) {
        if (draw(&rng) % 2) {
            command = (S_Command){.kind = in, .size = S_COMMAND_PAYLOAD};
            const int rc = S_CommandRingPush(&ring, &command);
            CHECK(rc == (in - out < 4 ? MOTECH_OK : MOTECH_ERR_FULL));
            in += rc == MOTECH_OK;
        } else {
            const int rc = S_CommandRingPop(&ring, &command);
            CHECK(rc == (in != out ? MOTECH_OK : MOTECH_ERR_NOT_FOUND));
            if (rc == MOTECH_OK)
                CHECK(command.kind == out++);
        }
    }
    command.size = S_COMMAND_PAYLOAD + 1;
    CHECK(S_CommandRingPush(&ring, &command) == MOTECH_ERR_INVALID);
    command.size = UINT32_MAX;
    CHECK(S_CommandRingPush(&ring, &command) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingPush(&ring, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingPop(&ring, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingInit(nullptr, 4) == MOTECH_ERR_INVALID);
    S_CommandRingFree(&ring);
    S_CommandRingFree(&ring);
    S_CommandRingFree(nullptr);
}

/**
 * Runs the mixer stress checks.
 *
 * @return 0 when every check passes.
 */
int main(void) {
    for (size_t i = 0; i < sizeof tone / sizeof tone[0]; i++)
        tone[i] = 8000;
    check_null_and_ids();
    check_hostile_descriptions();
    check_gain_and_pan();
    check_hostile_volume();
    check_polyphony();
    check_ring_full();
    check_odd_rates();
    check_pitch_extremes();
    check_release_and_restart();
    check_random_churn();
    check_reverb();
    check_ring_wrap();
    return 0;
}
