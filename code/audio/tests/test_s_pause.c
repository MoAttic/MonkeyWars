/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the pause of the mixer: a held voice falls silent at its place, a menu cue started later still sounds, and
 * the voice goes on from the same frame. Opening the pause menu silences every effect and voice line on the cartridge too.
 */
#include <stdlib.h>
#include <string.h>

#include "audio/s_mixer.h"
#include "audio/s_thread.h"
#include "check.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "test_mixer.h"

constexpr uint32_t RATE = 48000;
constexpr size_t BLOCK = 480;       /* 10 ms */
constexpr size_t GLIDE = 64;        /* the frames a voice takes to fall silent and to come back */
constexpr size_t SHOT_FRAMES = 2400; /* a one shot of 50 ms */
constexpr size_t LOOP_FRAMES = 700;
constexpr size_t BEFORE = 1000;     /* frames heard before the pause */
constexpr size_t PAUSED = 1500;     /* a pause of two rounds of the loop */
constexpr size_t TOTAL = 2800;

static const MoTechCvar *volume;
static int16_t shot_samples[SHOT_FRAMES];
static int16_t loop_samples[LOOP_FRAMES];
static const MoTechPcm shot_pcm = {shot_samples, SHOT_FRAMES, 1, RATE};
static const MoTechPcm loop_pcm = {loop_samples, LOOP_FRAMES, 1, RATE};
static const MoTechPlayDesc shot = {.pcm = &shot_pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
static const MoTechPlayDesc line = {.pcm = &shot_pcm, .audio_class = MOTECH_AUDIO_VOICE, .gain = 1.0f};
static const MoTechPlayDesc menu_cue = {.pcm = &shot_pcm, .audio_class = MOTECH_AUDIO_UI, .gain = 1.0f};
static const MoTechPlayDesc loop = {.pcm = &loop_pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};

/**
 * Mixes frames in pulls of one size.
 *
 * @param mixer The mixer.
 * @param out Receives the left channel, may be null.
 * @param frames The frame count.
 * @param pull The frames of one pull, at most BLOCK.
 * @return The number of frames that were not silent.
 */
static size_t mix(S_Mixer *mixer, int16_t *out, size_t frames, size_t pull)
{
    int16_t buffer[BLOCK * 2];
    size_t heard = 0;
    for (size_t done = 0; done < frames;) {
        const size_t n = frames - done < pull ? frames - done : pull;
        CHECK(S_MixerMix(mixer, buffer, n) == (int)n);
        for (size_t i = 0; i < n; i++) {
            heard += buffer[i * 2] != 0 || buffer[i * 2 + 1] != 0;
            if (out)
                out[done + i] = buffer[i * 2];
        }
        done += n;
    }
    return heard;
}

/** Creates a mixer at full volume. */
static S_Mixer *fresh(void)
{
    S_Mixer *mixer = test_mixer(RATE, volume, volume);
    CHECK(mixer != nullptr);
    return mixer;
}

/** A loop that nothing stops repeats for as long as the pause lasts, and a hold leaves no frame of it. */
static void check_loop_repeats_without_a_hold(void)
{
    S_Mixer *mixer = fresh();
    CHECK(S_MixerPlay(mixer, &loop) > 0);
    (void)mix(mixer, nullptr, BEFORE, BLOCK);
    CHECK(mix(mixer, nullptr, PAUSED, BLOCK) == PAUSED);
    CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_OK);
    (void)mix(mixer, nullptr, GLIDE, BLOCK);
    CHECK(mix(mixer, nullptr, PAUSED, BLOCK) == 0);
    S_MixerDestroy(mixer);
}

/**
 * Pauses one voice in the middle and compares it with the same voice never paused.
 *
 * @param desc The voice.
 * @param pull The frames of one pull.
 */
static void check_goes_on(const MoTechPlayDesc *desc, size_t pull)
{
    static int16_t plain[TOTAL];
    static int16_t paused[TOTAL];
    S_Mixer *reference = fresh();
    CHECK(S_MixerPlay(reference, desc) > 0);
    (void)mix(reference, plain, TOTAL, BLOCK);
    S_MixerDestroy(reference);

    S_Mixer *mixer = fresh();
    const int voice = S_MixerPlay(mixer, desc);
    (void)mix(mixer, paused, BEFORE, pull);
    CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_OK);
    (void)mix(mixer, paused + BEFORE, GLIDE, pull);
    for (size_t i = 1; i < GLIDE; i++)
        CHECK(abs(paused[BEFORE + i]) <= abs(plain[BEFORE + i]));
    CHECK(mix(mixer, nullptr, PAUSED, pull) == 0);
    CHECK(S_MixerVoiceActive(mixer, voice) && S_MixerActiveVoices(mixer) == 1);

    CHECK(S_MixerGameplayHold(mixer, false) == MOTECH_OK);
    (void)mix(mixer, paused + BEFORE + GLIDE, TOTAL - BEFORE - GLIDE, pull);
    CHECK(memcmp(paused, plain, BEFORE * sizeof plain[0]) == 0);
    const size_t back = BEFORE + 2 * GLIDE;
    CHECK(memcmp(paused + back, plain + back, (TOTAL - back) * sizeof plain[0]) == 0);
    CHECK(S_MixerVoiceActive(mixer, voice) == desc->loop); /* the one shot ended once, the loop goes on */
    S_MixerDestroy(mixer);
}

/** A menu cue started during the pause sounds, and neither it nor the resume starts a held voice again. */
static void check_menu_cue(void)
{
    S_Mixer *mixer = fresh();
    const int held = S_MixerPlay(mixer, &loop);
    (void)mix(mixer, nullptr, BEFORE, BLOCK);
    CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_OK);
    (void)mix(mixer, nullptr, BLOCK, BLOCK);
    const int cue = S_MixerPlay(mixer, &menu_cue);
    CHECK(mix(mixer, nullptr, SHOT_FRAMES, BLOCK) > SHOT_FRAMES / 2);
    CHECK(!S_MixerVoiceActive(mixer, cue) && S_MixerVoiceActive(mixer, held));
    CHECK(mix(mixer, nullptr, BLOCK, BLOCK) == 0);
    CHECK(S_MixerGameplayHold(mixer, false) == MOTECH_OK);
    CHECK(mix(mixer, nullptr, BLOCK, BLOCK) > 0 && S_MixerActiveVoices(mixer) == 1);
    S_MixerDestroy(mixer);
}

/** A held voice that is released or stopped ends in silence, and the resume brings nothing back. */
static void check_stopped_while_held(void)
{
    S_Mixer *mixer = fresh();
    const int released = S_MixerPlay(mixer, &loop);
    const int stopped = S_MixerPlay(mixer, &loop);
    (void)mix(mixer, nullptr, BEFORE, BLOCK);
    CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_OK);
    (void)mix(mixer, nullptr, BLOCK, BLOCK);
    CHECK(S_MixerRelease(mixer, released, 0) == MOTECH_OK && S_MixerStop(mixer, stopped) == MOTECH_OK);
    CHECK(mix(mixer, nullptr, BLOCK, BLOCK) == 0);
    CHECK(S_MixerActiveVoices(mixer) == 0);
    CHECK(S_MixerGameplayHold(mixer, false) == MOTECH_OK);
    CHECK(mix(mixer, nullptr, PAUSED, BLOCK) == 0);

    /* a release that the pause cuts short ends too */
    const int cut = S_MixerPlay(mixer, &loop);
    (void)mix(mixer, nullptr, BEFORE, BLOCK);
    CHECK(S_MixerRelease(mixer, cut, 0) == MOTECH_OK && S_MixerGameplayHold(mixer, true) == MOTECH_OK);
    (void)mix(mixer, nullptr, BLOCK, BLOCK);
    CHECK(S_MixerActiveVoices(mixer) == 0);
    S_MixerDestroy(mixer);
}

/** A sound started just before the pause is not heard until the resume, and then from its first frame. */
static void check_started_as_the_pause_opens(void)
{
    static int16_t plain[SHOT_FRAMES];
    static int16_t late[SHOT_FRAMES];
    S_Mixer *reference = fresh();
    CHECK(S_MixerPlay(reference, &shot) > 0);
    (void)mix(reference, plain, SHOT_FRAMES, BLOCK);
    S_MixerDestroy(reference);

    S_Mixer *mixer = fresh();
    CHECK(S_MixerPlay(mixer, &shot) > 0);
    CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_OK);
    CHECK(mix(mixer, nullptr, PAUSED, BLOCK) == 0);
    CHECK(S_MixerGameplayHold(mixer, false) == MOTECH_OK);
    (void)mix(mixer, late, SHOT_FRAMES, BLOCK);
    CHECK(memcmp(plain, late, sizeof plain) == 0);
    S_MixerDestroy(mixer);
}

/** Pausing again and again, also twice in a row, keeps one voice and leaves no sound behind in the pauses. */
static void check_quick_pauses(void)
{
    S_Mixer *mixer = fresh();
    const int voice = S_MixerPlay(mixer, &loop);
    (void)mix(mixer, nullptr, BEFORE, BLOCK);
    for (int i = 0; i < 20; i++) {
        CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_OK && S_MixerGameplayHold(mixer, true) == MOTECH_OK);
        (void)mix(mixer, nullptr, GLIDE, BLOCK);
        CHECK(mix(mixer, nullptr, BLOCK, BLOCK) == 0);
        CHECK(S_MixerGameplayHold(mixer, false) == MOTECH_OK && S_MixerGameplayHold(mixer, false) == MOTECH_OK);
        CHECK(mix(mixer, nullptr, BLOCK, BLOCK) > 0);
        CHECK(S_MixerActiveVoices(mixer) == 1 && S_MixerVoiceActive(mixer, voice));
    }
    /* a pause that opens and closes between two pulls changes nothing */
    CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_OK && S_MixerGameplayHold(mixer, false) == MOTECH_OK);
    CHECK(mix(mixer, nullptr, BLOCK, BLOCK) == BLOCK);
    S_MixerDestroy(mixer);
}

/** A missing mixer and a full ring are refused. */
static void check_refusals(void)
{
    CHECK(S_MixerGameplayHold(nullptr, true) == MOTECH_ERR_INVALID);
    S_Mixer *mixer = fresh();
    for (size_t i = 0; i < S_COMMAND_RING_DEFAULT; i++)
        CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_OK);
    CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_ERR_FULL);
    S_MixerDestroy(mixer);
}

/**
 * Runs the pause checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    volume = motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, "1", MOTECH_CVAR_ARCHIVE);
    CHECK(volume != nullptr);
    /* no sample is 0, so a silent frame is a frame with no voice, and each frame of the one shot tells its place */
    for (size_t i = 0; i < SHOT_FRAMES; i++)
        shot_samples[i] = (int16_t)(1000 + i);
    for (size_t i = 0; i < LOOP_FRAMES; i++)
        loop_samples[i] = (int16_t)(2000 + 7 * i);

    check_loop_repeats_without_a_hold();
    static const size_t pulls[] = {1, 37, 128, 480};
    for (size_t i = 0; i < sizeof pulls / sizeof pulls[0]; i++) {
        check_goes_on(&shot, pulls[i]);
        check_goes_on(&line, pulls[i]);
        check_goes_on(&loop, pulls[i]);
    }
    check_menu_cue();
    check_stopped_while_held();
    check_started_as_the_pause_opens();
    check_quick_pauses();
    check_refusals();
    motech_cvar_registry_destroy(cvars);
    return 0;
}
