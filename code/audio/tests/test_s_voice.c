/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the per voice pan and pitch, the voice state query and the music gain fade of the mixer.
 */
#include <math.h>
#include <stdlib.h>

#include "audio/s_mixer.h"
#include "check.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "test_mixer.h"

/**
 * Mixes a block and returns the largest absolute sample of one channel.
 *
 * @param mixer The mixer.
 * @param frames The frame count, at most 512.
 * @param channel 0 for left, 1 for right.
 * @return The peak.
 */
static int peak(S_Mixer *mixer, size_t frames, size_t channel)
{
    int16_t buf[1024];
    CHECK(S_MixerMix(mixer, buf, frames) == (int)frames);
    int top = 0;
    for (size_t i = 0; i < frames; i++)
        top = abs(buf[i * 2 + channel]) > top ? abs(buf[i * 2 + channel]) : top;
    return top;
}

/**
 * Runs the voice checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    const MoTechCvar *volume = motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, "1", MOTECH_CVAR_ARCHIVE);
    const MoTechCvar *music = motech_cvar_register(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1", MOTECH_CVAR_ARCHIVE);
    CHECK(volume && music);
    S_Mixer *mixer = test_mixer(48000, volume, music);
    CHECK(mixer != nullptr);

    static int16_t tone[4096];
    for (size_t i = 0; i < 4096; i++)
        tone[i] = 8000;
    const MoTechPcm pcm = {tone, 4096, 1, 48000};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};

    const int voice = S_MixerPlay(mixer, &desc);
    CHECK(voice > 0);
    CHECK(S_MixerVoiceActive(mixer, voice));
    CHECK(!S_MixerVoiceActive(mixer, voice + 1));
    CHECK(!S_MixerVoiceActive(mixer, 0));
    CHECK(peak(mixer, 64, 0) > 0 && peak(mixer, 64, 1) > 0);

    /* a full right pan silences the left channel */
    CHECK(S_MixerSetPan(mixer, voice, 1.0f) == MOTECH_OK);
    CHECK(peak(mixer, 64, 0) == 0);
    CHECK(peak(mixer, 64, 1) > 0);
    CHECK(S_MixerSetPan(mixer, voice + 1, 0.0f) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MixerSetPan(mixer, voice, NAN) == MOTECH_ERR_INVALID);

    /* pitch is refused at 0 and a stale id is not found */
    CHECK(S_MixerSetPitch(mixer, voice, 0.0f) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetPitch(mixer, voice + 1, 1.0f) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MixerSetPitch(mixer, voice, 2.0f) == MOTECH_OK);
    CHECK(peak(mixer, 64, 1) == 8000);

    CHECK(S_MixerStop(mixer, voice) == MOTECH_OK);
    CHECK(!S_MixerVoiceActive(mixer, voice));

    /* a one shot ends on its own and the state follows */
    const MoTechPlayDesc once = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    const int shot = S_MixerPlay(mixer, &once);
    CHECK(shot > 0 && S_MixerVoiceActive(mixer, shot));
    (void)peak(mixer, 512, 0);
    for (int i = 0; i < 8; i++)
        (void)peak(mixer, 512, 0);
    CHECK(!S_MixerVoiceActive(mixer, shot));

    /* the music fade validates its gain */
    CHECK(S_MixerMusicFade(mixer, 1.5f, 10) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMusicFade(mixer, -0.1f, 10) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMusicFade(nullptr, 0.5f, 10) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMusicFade(mixer, 0.5f, 10) == MOTECH_ERR_NOT_FOUND); /* no song plays */
    CHECK(S_MixerMusicFade(mixer, 0.0f, 0) == MOTECH_ERR_NOT_FOUND);
    (void)peak(mixer, 64, 0);

    /* numbers that are not finite, missing arguments and impossible sounds are refused */
    const int held = S_MixerPlay(mixer, &desc);
    CHECK(held > 0 && !S_MixerVoiceActive(mixer, -1) && !S_MixerVoiceActive(nullptr, held));
    static const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK(S_MixerSetGain(mixer, held, bad[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerSetPan(mixer, held, bad[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerSetPitch(mixer, held, bad[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerSetEffect(mixer, bad[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerMusicFade(mixer, bad[i], 10) == MOTECH_ERR_INVALID);
        const MoTechPlayDesc loud = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = bad[i]};
        const MoTechPlayDesc aside = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .pan = bad[i]};
        CHECK(S_MixerPlay(mixer, &loud) == MOTECH_ERR_INVALID && S_MixerPlay(mixer, &aside) == MOTECH_ERR_INVALID);
    }
    CHECK(S_MixerSetPitch(mixer, held, -1.0f) == MOTECH_ERR_INVALID);
    const MoTechPcm broken[] = {
        {nullptr, 16, 1, 48000}, {tone, 0, 1, 48000}, {tone, SIZE_MAX, 1, 48000},
        {tone, 16, 0, 48000},    {tone, 16, 3, 48000}, {tone, 16, 1, 0}, {tone, 16, 1, UINT32_MAX},
    };
    for (size_t i = 0; i < sizeof broken / sizeof broken[0]; i++) {
        const MoTechPlayDesc wrong = {.pcm = &broken[i], .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
        CHECK(S_MixerPlay(mixer, &wrong) == MOTECH_ERR_INVALID);
    }
    CHECK(S_MixerPlay(mixer, nullptr) == MOTECH_ERR_INVALID && S_MixerPlay(nullptr, &desc) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(nullptr, nullptr, 0) == MOTECH_ERR_INVALID && S_MixerMix(mixer, nullptr, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(mixer, nullptr, 0) == 0);
    CHECK(test_mixer(0, volume, music) == nullptr && test_mixer(UINT32_MAX, volume, music) == nullptr);
    CHECK(S_MixerVoiceActive(mixer, held));

    S_MixerDestroy(mixer);
    S_MixerDestroy(nullptr);
    motech_cvar_registry_destroy(cvars);
    return 0;
}
