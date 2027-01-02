/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of who gets a voice: two emitters within the restart guard, silent starts, and the voice that gives
 * way by priority, loudness and age when all of them play.
 */
#include <stdint.h>

#include "audio/s_mixer.h"
#include "check.h"
#include "motech/status.h"
#include "test_mixer.h"

constexpr uint32_t RATE = 48000;
constexpr size_t FRAMES = 4800; /* 100 ms, the length of each sound and past the restart guard */

static int16_t loud_samples[FRAMES];
static int16_t still_samples[FRAMES];
static const MoTechPcm loud = {loud_samples, FRAMES, 1, RATE};
static const MoTechPcm still = {still_samples, FRAMES, 1, RATE};

/** Mixes frames and gives the last one of the left channel. */
static int mix_to(S_Mixer *m, size_t frames)
{
    static int16_t out[2 * 512];
    int last = 0;
    while (frames) {
        const size_t n = frames < 512 ? frames : 512;
        CHECK(S_MixerMix(m, out, n) == (int)n);
        last = out[2 * (n - 1)];
        frames -= n;
    }
    return last;
}

/** Starts a sound of an emitter. */
static int start(S_Mixer *m, const MoTechPcm *pcm, float gain, bool loop, uint32_t priority, S_Emitter emitter)
{
    const MoTechPlayDesc desc = {.pcm = pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = gain, .loop = loop};
    const S_VoiceStart how = {.loop_end = (uint32_t)pcm->frames, .pitch = 1.0f, .priority = priority, .emitter = emitter};
    return S_MixerStart(m, &desc, &how);
}

/** Starts a loop of no emitter. */
static int hum(S_Mixer *m, float gain, uint32_t priority)
{
    return start(m, &still, gain, true, priority, (S_Emitter){0});
}

/** Two emitters fire the same sound at once and both are heard, one emitter is held to one start in 60 ms. */
static void check_emitters(const MoTechCvar *full)
{
    S_Mixer *m = test_mixer(RATE, full, full);
    CHECK(m != nullptr);
    const S_Emitter one = {.owner = 1}, two = {.owner = 2};
    const int first = start(m, &loud, 1.0f, false, 0, one);
    const int second = start(m, &loud, 1.0f, false, 0, two);
    const int again = start(m, &loud, 1.0f, false, 0, one);
    CHECK(first > 0 && second > first && again > second);
    CHECK(S_MixerVoiceActive(m, first) && S_MixerVoiceActive(m, second) && !S_MixerVoiceActive(m, again));

    /* with no owner the place tells emitters apart: a step is the same shooter, across the room is another */
    const S_Emitter here = {.placed = true};
    const S_Emitter step = {.placed = true, .position = {S_EMITTER_RADIUS / 2.0f, 0.0f, 0.0f}};
    const S_Emitter there = {.placed = true, .position = {0.0f, 0.0f, S_EMITTER_RADIUS * 4.0f}};
    CHECK(S_MixerVoiceActive(m, start(m, &loud, 1.0f, false, 0, here)));
    CHECK(!S_MixerVoiceActive(m, start(m, &loud, 1.0f, false, 0, step)));
    CHECK(S_MixerVoiceActive(m, start(m, &loud, 1.0f, false, 0, there)));
    CHECK(S_MixerActiveVoices(m) == 4);

    (void)mix_to(m, RATE * 60 / 1000);
    CHECK(S_MixerVoiceActive(m, start(m, &loud, 1.0f, false, 0, one)));
    S_MixerDestroy(m);
}

/** A silent one shot takes no voice, steals none and leaves the restart guard open. A silent loop keeps its place. */
static void check_silent(const MoTechCvar *full)
{
    S_Mixer *m = test_mixer(RATE, full, full);
    CHECK(m != nullptr);
    const S_Emitter one = {.owner = 1};
    const int silent = start(m, &loud, 0.0f, false, 9, one);
    CHECK(silent > 0 && !S_MixerVoiceActive(m, silent) && S_MixerActiveVoices(m) == 0);
    CHECK(S_MixerVoiceActive(m, start(m, &loud, 1.0f, false, 0, one)));
    CHECK(S_MixerVoiceActive(m, hum(m, 0.0f, 0)));

    int ids[MOTECH_AUDIO_MAX_VOICES];
    for (size_t i = 2; i < MOTECH_AUDIO_MAX_VOICES; i++)
        ids[i] = hum(m, 1.0f, 0);
    CHECK(S_MixerActiveVoices(m) == MOTECH_AUDIO_MAX_VOICES);
    CHECK(start(m, &still, 0.0f, false, 9, one) > ids[MOTECH_AUDIO_MAX_VOICES - 1]);
    for (size_t i = 2; i < MOTECH_AUDIO_MAX_VOICES; i++)
        CHECK(S_MixerVoiceActive(m, ids[i]));
    S_MixerDestroy(m);
}

/** The lowest priority gives way first, then the quietest, then the oldest, and a lesser newcomer is turned away. */
static void check_ranking(const MoTechCvar *full)
{
    S_Mixer *m = test_mixer(RATE, full, full);
    CHECK(m != nullptr);
    int ids[MOTECH_AUDIO_MAX_VOICES];
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++)
        ids[i] = hum(m, 0.5f, 5);
    CHECK(S_MixerSetGain(m, ids[7], 0.25f) == MOTECH_OK); /* the quietest of priority 5 */
    CHECK(S_MixerSetGain(m, ids[20], 0.25f) == MOTECH_OK);
    CHECK(hum(m, 1.0f, 4) == 0);
    CHECK(hum(m, 0.2f, 5) == 0);
    CHECK(S_MixerActiveVoices(m) == MOTECH_AUDIO_MAX_VOICES);

    /* equal quietness: the older one goes, then the other */
    const int a = hum(m, 0.25f, 5);
    CHECK(a > 0 && !S_MixerVoiceActive(m, ids[7]) && S_MixerVoiceActive(m, ids[20]));
    const int b = hum(m, 0.9f, 5);
    CHECK(b > 0 && !S_MixerVoiceActive(m, ids[20]) && S_MixerVoiceActive(m, a));

    /* a lower priority goes before a quieter voice, however loud it is */
    const int c = hum(m, 1.0f, 8);
    CHECK(c > 0 && !S_MixerVoiceActive(m, a));
    CHECK(S_MixerSetGain(m, ids[0], 1.0f) == MOTECH_OK);
    const int low = hum(m, 1.0f, 5);
    CHECK(low > 0 && !S_MixerVoiceActive(m, ids[1])); /* the oldest of the 0.5 voices left */

    /* a releasing voice has given its place up, whatever its rank */
    CHECK(S_MixerRelease(m, c, 1'000'000) == MOTECH_OK);
    CHECK(hum(m, 0.1f, 0) > 0 && !S_MixerVoiceActive(m, c));
    CHECK(S_MixerActiveVoices(m) == MOTECH_AUDIO_MAX_VOICES);
    S_MixerDestroy(m);
}

/** A stolen voice falls over its release time beside the new one, and more of them than there are places stay sound. */
static void check_stolen_release(const MoTechCvar *full)
{
    S_Mixer *m = test_mixer(RATE, full, full);
    CHECK(m != nullptr);
    const MoTechPlayDesc desc = {.pcm = &loud, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    const S_VoiceStart how = {.loop_end = FRAMES, .pitch = 1.0f, .release_us = 100'000};
    const int victim = S_MixerStart(m, &desc, &how);
    for (size_t i = 1; i < MOTECH_AUDIO_MAX_VOICES; i++)
        CHECK(hum(m, 1.0f, 5) > 0);
    CHECK(mix_to(m, 128) == 8000);
    CHECK(hum(m, 1.0f, 1) > 0 && !S_MixerVoiceActive(m, victim));
    const int falling = mix_to(m, RATE / 100);
    CHECK(falling > 0 && falling < 8000);
    CHECK(mix_to(m, RATE / 10) == 0);

    S_VoiceStart higher = how;
    for (size_t i = 0; i < 3 * MOTECH_AUDIO_MAX_VOICES; i++) {
        higher.priority = 6 + (uint32_t)i; /* above every voice, so each start steals one */
        higher.release_us = 1'000'000;
        CHECK(S_MixerStart(m, &desc, &higher) > 0);
        CHECK(mix_to(m, 16) >= 0);
    }
    CHECK(S_MixerActiveVoices(m) == MOTECH_AUDIO_MAX_VOICES);
    S_MixerDestroy(m);
}

int main(void)
{
    for (size_t i = 0; i < FRAMES; i++)
        loud_samples[i] = 8000;
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    CHECK(registry != nullptr);
    const MoTechCvar *full = motech_cvar_register(registry, "s_volume", "1", 0);
    CHECK(full != nullptr);
    check_emitters(full);
    check_silent(full);
    check_ranking(full);
    check_stolen_release(full);
    motech_cvar_registry_destroy(registry);
    return 0;
}
