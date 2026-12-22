/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the pull mixer: the MoTech audio conformance on a cvar registry, and MIDI music scaled by the volume cvars.
 */
#include <string.h>

#include "audio/s_mixer.h"
#include "check.h"
#include "motech/conformance.h"
#include "motech/cvar.h"
#include "test_bank.h"

/**
 * Table play_pcm over the mixer.
 *
 * @param self The mixer.
 * @param desc The voice description.
 * @return A voice id or a negative status.
 */
static int t_play(void *self, const MoTechPlayDesc *desc)
{
    return S_MixerPlay(self, desc);
}

/**
 * Table stop_voice over the mixer.
 *
 * @param self The mixer.
 * @param voice The voice id.
 * @return MOTECH_OK or a negative status.
 */
static int t_stop(void *self, int voice)
{
    return S_MixerStop(self, voice);
}

/**
 * Table set_gain over the mixer.
 *
 * @param self The mixer.
 * @param voice The voice id.
 * @param gain The linear gain.
 * @return MOTECH_OK or a negative status.
 */
static int t_gain(void *self, int voice, float gain)
{
    return S_MixerSetGain(self, voice, gain);
}

/**
 * Table mix_frames over the mixer.
 *
 * @param self The mixer.
 * @param out The frames.
 * @param frames The frame count.
 * @return The frame count or a negative status.
 */
static int t_mix(void *self, int16_t *out, size_t frames)
{
    return S_MixerMix(self, out, frames);
}

/* Format 0, division 96, a held C4 for two seconds then the end of track. */
static const uint8_t SONG[] = {
    'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
    'M', 'T', 'r', 'k', 0, 0, 0, 20,
    0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20,
    0x00, 0x90, 60, 100,
    0x81, 0x40, 0x80, 60, 0,
    0x00, 0xff, 0x2f, 0x00,
};

/**
 * Tells whether a block of frames holds a nonzero sample.
 *
 * @param mixer The mixer.
 * @return True when the next 256 frames are audible.
 */
static bool audible(S_Mixer *mixer)
{
    int16_t buf[512];
    CHECK(S_MixerMix(mixer, buf, 256) == 256);
    for (size_t i = 0; i < 512; i++)
        if (buf[i] != 0)
            return true;
    return false;
}

/**
 * Runs the mixer checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    const MoTechCvar *volume = motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, "0.8", MOTECH_CVAR_ARCHIVE);
    const MoTechCvar *music = motech_cvar_register(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0.25", MOTECH_CVAR_ARCHIVE);
    CHECK(volume && music);
    CHECK(S_MixerCreate(100, volume, music) == nullptr);
    CHECK(S_MixerCreate(48000, nullptr, music) == nullptr);
    S_Mixer *mixer = S_MixerCreate(48000, volume, music);
    CHECK(mixer != nullptr);

    const MoTechAudioApi api = {mixer, t_play, t_stop, t_gain, t_mix};
    MoTechConformance report;
    motech_conformance_init(&report, nullptr, nullptr);
    CHECK(motech_conformance_audio(&report, &api, cvars) == MOTECH_OK);
    CHECK(report.failed == 0);
    CHECK(S_MixerActiveVoices(mixer) == 0);

    /* every voice slot fills and the next play is refused */
    static int16_t tone[64] = {1000};
    const MoTechPcm pcm = {tone, 64, 1, 48000};
    const MoTechPlayDesc desc = {&pcm, MOTECH_AUDIO_SFX, 1.0f, 0.0f, true};
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++)
        CHECK(S_MixerPlay(mixer, &desc) > 0);
    CHECK(S_MixerPlay(mixer, &desc) == MOTECH_ERR_FULL);
    CHECK(S_MixerActiveVoices(mixer) == MOTECH_AUDIO_MAX_VOICES);

    /* music is silent at music volume 0 and heard at 1 */
    S_Mixer *songs = S_MixerCreate(48000, volume, music);
    CHECK(songs != nullptr);
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    /* a song with no instrument bank is refused and the caller keeps it */
    CHECK(S_MixerMusicPlay(songs, song, 1.0f, false) == MOTECH_ERR_CONTRACT);
    S_MidiBank *bank = bank_make();
    S_MidiSongSetBank(song, bank);
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_VOLUME, "1") == MOTECH_OK);
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1") == MOTECH_OK);
    CHECK(S_MixerMusicPlay(songs, song, 1.0f, false) == MOTECH_OK);
    CHECK(audible(songs));
    CHECK(S_MixerMusicActive(songs));
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0") == MOTECH_OK);
    CHECK(!audible(songs));
    CHECK(S_MixerMusicStop(songs) == MOTECH_OK);
    CHECK(!audible(songs));
    CHECK(!S_MixerMusicActive(songs));

    S_MixerDestroy(songs);
    S_MidiBankFree(bank);
    S_MixerDestroy(mixer);
    motech_cvar_registry_destroy(cvars);
    return 0;
}
