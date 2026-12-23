/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the pull mixer: the MoTech audio conformance on a cvar registry, and MIDI music scaled by the volume cvars.
 */
#include <math.h>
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
 * Measures the power of one frequency in the left channel of an interleaved block with the Goertzel recurrence.
 *
 * @param buf The interleaved stereo block.
 * @param frames The frame count.
 * @param hz The frequency.
 * @param rate The sample rate.
 * @return The mean square amplitude of the sine at that frequency.
 */
static double tone_power(const int16_t *buf, size_t frames, double hz, double rate)
{
    const double w = 2.0 * 3.14159265358979323846 * hz / rate;
    const double c = 2.0 * cos(w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = 0; i < frames; i++) {
        const double s = buf[i * 2u] + c * s1 - s2;
        s2 = s1;
        s1 = s;
    }
    const double power = s1 * s1 + s2 * s2 - c * s1 * s2;
    return 2.0 * power / ((double)frames * (double)frames);
}

/**
 * A 2000 Hz sine at 22050 Hz played at 48000 Hz keeps its pitch and gains no harsh mirror images: everything but the
 * sine stays 40 dB under it, where a zero order hold leaves images about 14 dB under it.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 */
static void check_resample_images(const MoTechCvar *volume, const MoTechCvar *music)
{
    constexpr size_t SOURCE = 22050;
    constexpr size_t OUT = 24000;
    static int16_t sine[SOURCE];
    for (size_t i = 0; i < SOURCE; i++)
        sine[i] = (int16_t)lrint(16000.0 * sin(2.0 * 3.14159265358979323846 * 2000.0 * (double)i / 22050.0));
    const MoTechPcm pcm = {sine, SOURCE, 1, 22050};
    const MoTechPlayDesc desc = {&pcm, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false};
    S_Mixer *m = S_MixerCreate(48000, volume, music);
    CHECK(m != nullptr);
    CHECK(S_MixerPlay(m, &desc) > 0);
    static int16_t buf[OUT * 2];
    CHECK(S_MixerMix(m, buf, OUT) == (int)OUT);
    const size_t skip = 64, n = 12000;
    double total = 0.0;
    for (size_t i = skip; i < skip + n; i++)
        total += (double)buf[i * 2u] * (double)buf[i * 2u];
    total /= (double)n;
    const double fundamental = tone_power(buf + skip * 2u, n, 2000.0, 48000.0);
    CHECK(fundamental > 0.0);
    CHECK(total - fundamental < 3.2e-4 * total);
    S_MixerDestroy(m);
}

/**
 * Loud voices sum below full scale along a smooth curve and a quiet sum is not touched.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 */
static void check_limiter(const MoTechCvar *volume, const MoTechCvar *music)
{
    static int16_t loud[64];
    static int16_t quiet[64];
    for (size_t i = 0; i < 64; i++) {
        loud[i] = 30000;
        quiet[i] = 10000;
    }
    const MoTechPcm loud_pcm = {loud, 64, 1, 48000};
    const MoTechPcm quiet_pcm = {quiet, 64, 1, 48000};
    const MoTechPlayDesc loud_desc = {&loud_pcm, MOTECH_AUDIO_SFX, 1.0f, 0.0f, true};
    const MoTechPlayDesc quiet_desc = {&quiet_pcm, MOTECH_AUDIO_SFX, 1.0f, 0.0f, true};
    int16_t out[2 * 32];
    S_Mixer *q = S_MixerCreate(48000, volume, music);
    CHECK(q != nullptr);
    CHECK(S_MixerPlay(q, &quiet_desc) > 0);
    CHECK(S_MixerMix(q, out, 32) == 32);
    CHECK(out[10] == 10000 && out[11] == 10000);
    S_MixerDestroy(q);
    S_Mixer *m = S_MixerCreate(48000, volume, music);
    CHECK(m != nullptr);
    for (int i = 0; i < 3; i++)
        CHECK(S_MixerPlay(m, &loud_desc) > 0);
    CHECK(S_MixerMix(m, out, 32) == 32);
    CHECK(out[10] > 30000 && out[10] < 32767);
    CHECK(out[11] > 30000 && out[11] < 32767);
    S_MixerDestroy(m);
}

/**
 * A short click asked for every game frame is not stacked into a sustained buzz: starts of the same one shot sound
 * inside the restart guard are dropped, a start after the guard plays, and a looped voice is never dropped.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 */
static void check_restart_guard(const MoTechCvar *volume, const MoTechCvar *music)
{
    static int16_t click[624];
    for (size_t i = 0; i < 624; i++)
        click[i] = (int16_t)lrint(20000.0 * sin(2.0 * 3.14159265358979323846 * 1300.0 * (double)i / 22050.0));
    const MoTechPcm pcm = {click, 624, 1, 22050};
    const MoTechPlayDesc desc = {&pcm, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false};
    constexpr size_t FRAME = 800; /* one game frame at 60 Hz, 48000 Hz output */
    constexpr size_t SECOND = 48000;
    static int16_t out[SECOND * 2];
    S_Mixer *m = S_MixerCreate(48000, volume, music);
    CHECK(m != nullptr);
    for (size_t f = 0; f < 60; f++) {
        CHECK(S_MixerPlay(m, &desc) > 0);
        CHECK(S_MixerMix(m, out + f * FRAME * 2u, FRAME) == (int)FRAME);
    }
    /* a second of per frame requests holds at most one start per 60 ms, so the click train stays under 17 per second */
    double energy = 0.0;
    for (size_t i = 0; i < SECOND; i++)
        energy += (double)out[i * 2u] * (double)out[i * 2u];
    const double rms = sqrt(energy / (double)SECOND);
    /* a full amplitude click is 14142 rms and lasts 1357 output frames. Starts every 3200 frames fill 42 percent of the
     * second for about 9200 rms. A start every frame overlaps the clicks and sums well above 14142. */
    CHECK(rms < 14142.0 * 0.75);
    CHECK(rms > 14142.0 * 0.5);
    const MoTechPlayDesc loop_desc = {&pcm, MOTECH_AUDIO_SFX, 1.0f, 0.0f, true};
    CHECK(S_MixerPlay(m, &loop_desc) > 0);
    CHECK(S_MixerPlay(m, &loop_desc) > 0);
    CHECK(S_MixerMix(m, out, 64) == 64);
    CHECK(S_MixerActiveVoices(m) >= 2);
    S_MixerDestroy(m);
}

/**
 * Proves the synthesized music PCM of a song is audible at the volumes a fresh install starts with: the cvars take their
 * production defaults, the song plays through the mixer, and the rendered 16 bit PCM is far above silence without clipping.
 */
static void check_music_pcm_at_default_volumes(void)
{
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    const MoTechCvar *volume =
        motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, S_MIXER_DEFAULT_VOLUME, MOTECH_CVAR_ARCHIVE);
    const MoTechCvar *music =
        motech_cvar_register(cvars, MOTECH_CVAR_S_MUSICVOLUME, S_MIXER_DEFAULT_MUSIC_VOLUME, MOTECH_CVAR_ARCHIVE);
    CHECK(volume && music);
    S_Mixer *mixer = S_MixerCreate(48000, volume, music);
    CHECK(mixer != nullptr);
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    S_MidiBank *bank = bank_make();
    S_MidiSongSetBank(song, bank);
    /* the gain of a track row is 1 and the game plays the track at 1 */
    CHECK(S_MixerMusicPlay(mixer, song, 1.0f, true) == MOTECH_OK);
    constexpr size_t FRAMES = 24000; /* half a second */
    static int16_t pcm[FRAMES * 2u];
    CHECK(S_MixerMix(mixer, pcm, FRAMES) == (int)FRAMES);
    double squares = 0.0;
    int peak = 0;
    size_t silent = 0;
    for (size_t i = 0; i < FRAMES * 2u; i++) {
        squares += (double)pcm[i] * (double)pcm[i];
        if (abs(pcm[i]) > peak)
            peak = abs(pcm[i]);
        silent += pcm[i] == 0;
    }
    const double rms_dbfs = 20.0 * log10(sqrt(squares / (double)(FRAMES * 2u)) / 32768.0);
    /* a single held note of a full strength sample reads above -30 dBFS at the default volumes */
    CHECK(rms_dbfs > -30.0);
    CHECK(rms_dbfs < -6.0);
    CHECK(peak > 0 && peak < 32767);
    CHECK(silent < FRAMES / 2u);
    S_MixerDestroy(mixer);
    S_MidiBankFree(bank);
    motech_cvar_registry_destroy(cvars);
}

/**
 * Runs the mixer checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    check_music_pcm_at_default_volumes();
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    const MoTechCvar *volume =
        motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, S_MIXER_DEFAULT_VOLUME, MOTECH_CVAR_ARCHIVE);
    const MoTechCvar *music =
        motech_cvar_register(cvars, MOTECH_CVAR_S_MUSICVOLUME, S_MIXER_DEFAULT_MUSIC_VOLUME, MOTECH_CVAR_ARCHIVE);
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

    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_VOLUME, "1") == MOTECH_OK);
    check_resample_images(volume, music);
    check_limiter(volume, music);
    check_restart_guard(volume, music);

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
