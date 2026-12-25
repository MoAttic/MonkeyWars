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
    const MoTechPlayDesc desc = {&pcm, MOTECH_AUDIO_SFX, 1.0f, 0.0f, true};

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
    const MoTechPlayDesc once = {&pcm, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false};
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
    CHECK(S_MixerMusicFade(mixer, 0.5f, 10) == MOTECH_OK);
    CHECK(S_MixerMusicFade(mixer, 0.0f, 0) == MOTECH_OK);
    (void)peak(mixer, 64, 0);

    S_MixerDestroy(mixer);
    motech_cvar_registry_destroy(cvars);
    return 0;
}
