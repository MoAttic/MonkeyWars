/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Effect bus determinism: impulse responses, the wet and dry split, isolation between buses
 * and a long silence.
 */
#include <math.h>

#include "audio/tests/test_mixer.h"
#include "audio/s_reverb.h"
#include "det.h"
#include "motech/status.h"

typedef struct Impulse {
    uint32_t rate;
    float height;
} Impulse;

/** Digests one second of the response to a single frame. */
static uint64_t response(MoTechEcho *reverb, const Impulse *impulse) {
    uint64_t hash = DET_SEED;
    bool heard = false;
    for (uint32_t i = 0; i < impulse->rate; i++) {
        const float wet = test_echo(reverb, i == 0 ? impulse->height : 0.0f);
        CHECK(isfinite(wet) && fabsf(wet) <= 4.0f * fabsf(impulse->height));
        heard = heard || wet != 0.0f;
        det_digest(&hash, &wet, sizeof wet);
    }
    CHECK(heard);
    return hash;
}

static uint64_t fresh_response(const void *arg) {
    const Impulse *impulse = arg;
    MoTechEcho *reverb = S_ReverbCreate(impulse->rate);
    CHECK(reverb);
    const uint64_t hash = response(reverb, impulse);
    motech_echo_destroy(reverb);
    return hash;
}

static void check_impulse(void) {
    static const Impulse cases[] = {
        {8000, 16000.0f}, {DET_RATE, 16000.0f}, {48000, 16000.0f}, {DET_RATE, 8000.0f}};
    uint64_t seen[4];
    for (size_t i = 0; i < 4; i++) {
        seen[i] = det_poisoned(fresh_response, &cases[i]);
        for (size_t k = 0; k < i; k++)
            CHECK(seen[i] != seen[k]);
    }
    CHECK(S_ReverbCreate(7999) == nullptr && S_ReverbCreate(192001) == nullptr);

    /* a bus full of noise neither leaks into another nor survives being destroyed */
    MoTechEcho *busy = S_ReverbCreate(DET_RATE);
    CHECK(busy);
    for (int i = 0; i < 6000; i++)
        (void)test_echo(busy, (float)((i * 7919) % 30000 - 15000));
    MoTechEcho *quiet = S_ReverbCreate(DET_RATE);
    CHECK(quiet && response(quiet, &cases[1]) == seen[1]);
    motech_echo_destroy(quiet);
    motech_echo_destroy(busy);
    CHECK(fresh_response(&cases[1]) == seen[1]);
}

static void check_long_silence(void) {
    MoTechEcho *reverb = S_ReverbCreate(8000);
    CHECK(reverb);
    for (int i = 0; i < 4000; i++)
        (void)test_echo(reverb, i % 2 ? 32767.0f : -32768.0f);
    for (int i = 0; i < 8000 * 30; i++)
        CHECK(isfinite(test_echo(reverb, 0.0f)));
    for (int i = 0; i < 8000 * 10; i++)
        CHECK(test_echo(reverb, 0.0f) == 0.0f);
    motech_echo_destroy(reverb);
}

static void check_split(void) {
    float dry, wet, last_wet = -1.0f;
    for (unsigned effect = 0; effect <= 127; effect++) {
        S_ReverbSplit(effect, &dry, &wet);
        CHECK(fabsf(dry * dry + wet * wet - 1.0f) < 1e-5f && wet > last_wet);
        last_wet = wet;
    }
    CHECK(dry == 0.0f && wet == 1.0f);
    S_ReverbSplit(0, &dry, &wet);
    CHECK(dry == 1.0f && wet == 0.0f);
    S_ReverbSplit(1000, &dry, &wet);
    CHECK(dry == 0.0f && wet == 1.0f);
}

typedef struct Blend {
    float effect;
    bool set;
} Blend;

/** One short sound through the mixer and its echo. */
static uint64_t blend(const void *arg) {
    const Blend *b = arg;
    static DetSound sound;
    det_sound(&sound, 5, 1, DET_RATE);
    const MoTechCvar volume = det_cvar(1.0f), music = det_cvar(1.0f);
    S_Mixer *m = test_mixer(DET_RATE, &volume, &music);
    CHECK(m);
    if (b->set)
        CHECK(S_MixerSetEffect(m, b->effect) == MOTECH_OK);
    const MoTechPlayDesc desc = {.pcm = &sound.pcm, .gain = 1.0f};
    CHECK(S_MixerPlay(m, &desc) > 0);
    uint64_t hash = DET_SEED;
    CHECK(det_render(m, &hash, 8192, 441) > 0);
    CHECK(S_MixerActiveVoices(m) == 0);
    S_MixerDestroy(m);
    return hash;
}

static void check_blend(void) {
    const Blend untouched = {0}, dry = {.effect = 0.0f, .set = true};
    const Blend half = {.effect = 0.5f, .set = true}, wet = {.effect = 1.0f, .set = true};
    const uint64_t plain = det_poisoned(blend, &untouched);
    CHECK(det_poisoned(blend, &dry) == plain);
    const uint64_t mixed = det_poisoned(blend, &half);
    const uint64_t echo = det_poisoned(blend, &wet);
    CHECK(mixed != plain && echo != plain && echo != mixed);
}

/** After a long silence the mixer answers a sound as a new mixer does. */
static void check_mixer_silence(void) {
    static DetSound sound;
    det_sound(&sound, 9, 1, DET_RATE);
    const MoTechCvar volume = det_cvar(1.0f), music = det_cvar(1.0f);
    S_Mixer *m = test_mixer(DET_RATE, &volume, &music);
    CHECK(m && S_MixerSetEffect(m, 1.0f) == MOTECH_OK);
    const MoTechPlayDesc desc = {.pcm = &sound.pcm, .gain = 1.0f};
    uint64_t first = DET_SEED, silent = DET_SEED, second = DET_SEED;
    CHECK(S_MixerPlay(m, &desc) > 0);
    CHECK(det_render(m, &first, 4096, 512) > 0);
    (void)det_render(m, &silent, (size_t)DET_RATE * 15, 4096);
    CHECK(det_render(m, &silent, DET_RATE, 4096) == 0);
    CHECK(S_MixerPlay(m, &desc) > 0);
    (void)det_render(m, &second, 4096, 512);
    CHECK(first == second);
    S_MixerDestroy(m);
}

int det_test_reverb(void) {
    check_impulse();
    check_long_silence();
    check_split();
    check_blend();
    check_mixer_silence();
    return 0;
}
