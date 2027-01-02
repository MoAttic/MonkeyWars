/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the pull mixer: the MoTech audio conformance on a cvar registry, and MIDI music scaled by the volume cvars.
 */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_mixer.h"
#include "check.h"
#include "motech/conformance.h"
#include "motech/cvar.h"
#include "test_bank.h"
#include "test_mixer.h"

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
 * Table mix_frames over the mixer. One thread sets the volumes and mixes here, so it hands them over first.
 *
 * @param self The mixer.
 * @param out The frames.
 * @param frames The frame count.
 * @return The frame count or a negative status.
 */
static int t_mix(void *self, int16_t *out, size_t frames)
{
    S_MixerReadVolumes(self);
    return S_MixerMix(self, out, frames);
}

/**
 * Table set_gameplay_hold over the mixer.
 *
 * @param self The mixer.
 * @param held True to hold.
 * @return MOTECH_OK or a negative status.
 */
static int t_hold(void *self, bool held)
{
    return S_MixerGameplayHold(self, held);
}

/** Mixes one block, counts the voices live after it and tells whether it sounded. */
static bool block_sounds(S_Mixer *mixer, size_t *live)
{
    int16_t out[128] = {0};
    CHECK(S_MixerMix(mixer, out, 64) == 64);
    *live = S_MixerActiveVoices(mixer);
    bool heard = false;
    for (size_t i = 0; i < 128; i++)
        heard = heard || out[i] != 0;
    return heard;
}

/** A hold ends a new one shot at once, keeps a new loop for the release and ends a voice released during it. */
static void check_gameplay_hold(S_Mixer *mixer)
{
    static int16_t tone[256];
    for (size_t i = 0; i < 256; i++)
        tone[i] = 8000;
    const MoTechPcm pcm = {tone, 256, 1, 48000};
    const MoTechPlayDesc shot = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_VOICE, .gain = 1.0f};
    const MoTechPlayDesc loop = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    size_t live = 0;
    CHECK(S_MixerGameplayHold(nullptr, true) == MOTECH_ERR_INVALID);
    S_MixerReadVolumes(mixer); /* the conformance run put them back after its last mix */
    CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_OK);
    CHECK(S_MixerPlay(mixer, &shot) > 0);
    const int waits = S_MixerPlay(mixer, &loop);
    CHECK(waits > 0 && !block_sounds(mixer, &live) && live == 1);
    CHECK(S_MixerGameplayHold(mixer, false) == MOTECH_OK);
    CHECK(block_sounds(mixer, &live) && live == 1);
    CHECK(S_MixerGameplayHold(mixer, true) == MOTECH_OK);
    (void)block_sounds(mixer, &live); /* it falls silent over these 64 frames */
    CHECK(live == 1 && S_MixerRelease(mixer, waits, 0) == MOTECH_OK);
    CHECK(!block_sounds(mixer, &live) && live == 0);
    CHECK(S_MixerGameplayHold(mixer, false) == MOTECH_OK);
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

/** The loudest left sample of one looping voice of a class at the volumes the cvars hold now. */
static int class_level(const S_MixerVolumes *volumes, uint32_t audio_class)
{
    static int16_t tone[64];
    for (size_t i = 0; i < 64; i++)
        tone[i] = 8000;
    const MoTechPcm pcm = {tone, 64, 1, 48000};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = audio_class, .gain = 1.0f, .pan = -1.0f, .loop = true};
    S_Mixer *mixer = S_MixerCreate(48000, volumes, MOTECH_AUDIO_MAX_VOICES);
    CHECK(mixer != nullptr);
    CHECK(S_MixerPlay(mixer, &desc) > 0);
    static int16_t block[512];
    CHECK(S_MixerMix(mixer, block, 256) == 256);
    int loudest = 0;
    for (size_t i = 0; i < 256; i++)
        loudest = abs(block[2 * i]) > loudest ? abs(block[2 * i]) : loudest;
    S_MixerDestroy(mixer);
    return loudest;
}

/** s_sfxvolume scales effects only, s_voicevolume voices only and s_volume both. */
static void check_class_volumes(MoTechCvarRegistry *cvars, const S_MixerVolumes *volumes)
{
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_VOLUME, "1") == MOTECH_OK);
    const int full = class_level(volumes, MOTECH_AUDIO_SFX);
    CHECK(full > 4000 && class_level(volumes, MOTECH_AUDIO_VOICE) == full);
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_SFXVOLUME, "0") == MOTECH_OK);
    CHECK(class_level(volumes, MOTECH_AUDIO_SFX) == 0 && class_level(volumes, MOTECH_AUDIO_VOICE) == full);
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_SFXVOLUME, "1") == MOTECH_OK);
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_VOICEVOLUME, "0") == MOTECH_OK);
    CHECK(class_level(volumes, MOTECH_AUDIO_VOICE) == 0 && class_level(volumes, MOTECH_AUDIO_SFX) == full);
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_VOICEVOLUME, "0.5") == MOTECH_OK);
    const int half = class_level(volumes, MOTECH_AUDIO_VOICE);
    CHECK(half > full / 2 - 100 && half < full / 2 + 100);
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_VOICEVOLUME, "1") == MOTECH_OK);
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
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    S_Mixer *m = test_mixer(48000, volume, music);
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
 * Loud voices are turned down together to the ceiling of the limiter and a quiet sum is not touched. The float mix keeps
 * the whole sum for the output stage.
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
    const MoTechPlayDesc loud_desc = {.pcm = &loud_pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    const MoTechPlayDesc quiet_desc = {.pcm = &quiet_pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    int16_t out[2 * 32];
    S_Mixer *q = test_mixer(48000, volume, music);
    CHECK(q != nullptr);
    CHECK(S_MixerPlay(q, &quiet_desc) > 0);
    CHECK(S_MixerMix(q, out, 32) == 32);
    CHECK(out[10] == 10000 && out[11] == 10000);
    S_MixerDestroy(q);
    S_Mixer *m = test_mixer(48000, volume, music);
    CHECK(m != nullptr);
    for (int i = 0; i < 3; i++)
        CHECK(S_MixerPlay(m, &loud_desc) > 0);
    CHECK(S_MixerMix(m, out, 32) == 32);
    CHECK(out[10] == S_PEAK_16 && out[11] == S_PEAK_16);
    float whole[2 * 32];
    float songs[2 * 32];
    const S_Buses buses = {.game = whole, .music = songs};
    CHECK(S_MixerMixFloat(m, &buses, 32) == 32 && whole[10] == 90000.0f / 32768.0f && whole[11] == whole[10]);
    CHECK(S_MixerMixFloat(m, &buses, 0) == 0 && S_MixerMixFloat(m, nullptr, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMixFloat(m, &(S_Buses){.game = whole}, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMixFloat(m, &(S_Buses){.music = songs}, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMixFloat(nullptr, &buses, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMixFloat(m, &buses, (size_t)INT_MAX + 1u) == MOTECH_ERR_INVALID);
    S_MixerDestroy(m);
}

constexpr size_t BUS_FRAMES = 9600; /* long enough for the echo of the song and of the effect */

/* What a run of check_buses plays, and the two buses it hears. */
typedef struct BusRun {
    bool song, voices;
    float game[2 * BUS_FRAMES], music[2 * BUS_FRAMES];
} BusRun;

/**
 * Mixes a song that stands on the left and feeds the echo, an effect on the right that feeds it too and a menu cue, or a
 * part of them.
 *
 * @param volume The master volume cvar.
 * @param level The music volume cvar.
 * @param run What to play. Receives the buses.
 */
static void run_buses(const MoTechCvar *volume, const MoTechCvar *level, BusRun *run)
{
    static const uint8_t LEFT_SONG[] = {
        'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
        'M', 'T', 'r', 'k', 0, 0, 0, 21,
        0x00, 0xb0, 10, 0,
        0x00, 0xb0, 91, 64,
        0x00, 0x90, 60, 100,
        0x81, 0x40, 0x80, 60, 0,
        0x00, 0xff, 0x2f, 0x00,
    };
    static int16_t tone[64] = {9000, -9000, 4000};
    const MoTechPcm pcm = {tone, 64, 1, 48000};
    const MoTechPlayDesc effect = {
        .pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .pan = 1.0f, .loop = true};
    const MoTechPlayDesc cue = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_UI, .gain = 0.5f, .loop = true};
    S_Mixer *m = test_mixer(48000, volume, level);
    S_MidiBank *bank = bank_make();
    CHECK(m != nullptr && S_MixerSetEffect(m, 0.5f) == MOTECH_OK);
    if (run->song) {
        S_MidiSong *song = nullptr;
        CHECK(S_MidiParse(LEFT_SONG, sizeof LEFT_SONG, &song) == MOTECH_OK);
        S_MidiSongSetBank(song, bank);
        CHECK(S_MixerMusicPlay(m, song, 1.0f, false, 0) == MOTECH_OK);
    }
    if (run->voices)
        CHECK(S_MixerPlay(m, &effect) > 0 && S_MixerPlay(m, &cue) > 0);
    const S_Buses buses = {.game = run->game, .music = run->music};
    CHECK(S_MixerMixFloat(m, &buses, BUS_FRAMES) == (int)BUS_FRAMES);
    S_MixerDestroy(m);
    S_MidiBankFree(bank);
}

/**
 * Adds up how loud one side of a bus is.
 *
 * @param bus The bus, BUS_FRAMES long.
 * @param side 0 for left, 1 for right.
 * @return The sum of the magnitudes.
 */
static double side_sum(const float *bus, size_t side)
{
    double sum = 0.0;
    for (size_t f = 0; f < BUS_FRAMES; f++)
        sum += fabs((double)bus[f * 2u + side]);
    return sum;
}

/**
 * Tells whether two buses hold the same samples.
 *
 * @param a A bus, BUS_FRAMES long.
 * @param b Another one.
 * @return True when no sample differs.
 */
static bool same_bus(const float *a, const float *b)
{
    size_t same = 0;
    while (same < 2 * BUS_FRAMES && a[same] == b[same])
        same++;
    return same == 2 * BUS_FRAMES;
}

/**
 * A song and its echo sound on the music bus alone and every other voice with its echo on the game bus alone, so neither
 * changes a sample of the other bus. A voice of the music class joins the songs.
 *
 * @param volume The master volume cvar.
 * @param level The music volume cvar.
 */
static void check_buses(const MoTechCvar *volume, const MoTechCvar *level)
{
    static BusRun song = {.song = true};
    static BusRun voices = {.voices = true};
    static BusRun both = {.song = true, .voices = true};
    run_buses(volume, level, &song);
    run_buses(volume, level, &voices);
    run_buses(volume, level, &both);
    CHECK(side_sum(song.game, 0) == 0.0 && side_sum(song.game, 1) == 0.0);
    CHECK(side_sum(voices.music, 0) == 0.0 && side_sum(voices.music, 1) == 0.0);
    CHECK(side_sum(song.music, 1) > 0.0 && side_sum(song.music, 0) > 1.5 * side_sum(song.music, 1));
    CHECK(side_sum(voices.game, 1) > side_sum(voices.game, 0));
    CHECK(same_bus(both.music, song.music));
    CHECK(same_bus(both.game, voices.game));

    static int16_t flat[64];
    for (size_t i = 0; i < 64; i++)
        flat[i] = 8192;
    const MoTechPcm pcm = {flat, 64, 1, 48000};
    const MoTechPlayDesc jingle = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_MUSIC, .gain = 1.0f, .pan = -1.0f, .loop = true};
    float game[2 * 32], music[2 * 32];
    S_Mixer *m = test_mixer(48000, volume, volume);
    CHECK(m != nullptr && S_MixerPlay(m, &jingle) > 0);
    CHECK(S_MixerMixFloat(m, &(S_Buses){.game = game, .music = music}, 32) == 32);
    for (size_t f = 0; f < 32; f++)
        CHECK(music[2 * f] == 0.25f && music[2 * f + 1] == 0.0f && game[2 * f] == 0.0f && game[2 * f + 1] == 0.0f);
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
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    constexpr size_t FRAME = 800; /* one game frame at 60 Hz, 48000 Hz output */
    constexpr size_t SECOND = 48000;
    static int16_t out[SECOND * 2];
    S_Mixer *m = test_mixer(48000, volume, music);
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
    const MoTechPlayDesc loop_desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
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
    S_Mixer *mixer = test_mixer(48000, volume, music);
    CHECK(mixer != nullptr);
    S_MidiSong *song = nullptr;
    /* the effects and voices a fresh install starts with are at full volume */
    CHECK(strcmp(S_MIXER_DEFAULT_SFX_VOLUME, "1") == 0 && strcmp(S_MIXER_DEFAULT_VOICE_VOLUME, "1") == 0);
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    S_MidiBank *bank = bank_make();
    S_MidiSongSetBank(song, bank);
    /* the gain of a track row is 1 and the game plays the track at 1 */
    CHECK(S_MixerMusicPlay(mixer, song, 1.0f, true, 0) == MOTECH_OK);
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
 * Finds the largest step between two neighbouring frames of the left channel.
 *
 * @param buf The interleaved stereo block.
 * @param frames The frame count.
 * @param last The frame before the block, updated to its last one.
 * @return The step.
 */
static int largest_step(const int16_t *buf, size_t frames, int *last)
{
    int step = 0;
    for (size_t i = 0; i < frames; i++) {
        const int now = buf[i * 2u];
        step = abs(now - *last) > step ? abs(now - *last) : step;
        *last = now;
    }
    return step;
}

/**
 * Gain and pan changes and the release of a voice make no step: the game moves its sounds thirty times a second, and a gain
 * that jumped each time was heard as crackle. A constant sound shows the gain alone.
 *
 * @param volume The master volume cvar, at 1.
 * @param music The music volume cvar.
 */
static void check_no_clicks(const MoTechCvar *volume, const MoTechCvar *music)
{
    static int16_t flat[256];
    for (size_t i = 0; i < 256; i++)
        flat[i] = 16000;
    const MoTechPcm pcm = {flat, 256, 1, 22050};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    S_Mixer *m = test_mixer(22050, volume, music);
    CHECK(m != nullptr);
    const int voice = S_MixerPlay(m, &desc);
    CHECK(voice > 0);
    int16_t buf[2 * 735]; /* one built game frame */
    CHECK(S_MixerMix(m, buf, 735) == 735);
    int last = buf[(size_t)2 * 734];
    CHECK(last == 16000);
    static const float gains[] = {0.5f, 0.9f, 0.3f, 1.0f};
    for (size_t i = 0; i < 4; i++) {
        CHECK(S_MixerSetGain(m, voice, gains[i]) == MOTECH_OK);
        CHECK(S_MixerMix(m, buf, 735) == 735);
        CHECK(largest_step(buf, 735, &last) <= 16000 * 7 / 640 + 2); /* 0.7 of the sound over 64 frames */
        CHECK(abs(last - (int)lrintf(16000.0f * gains[i])) <= 1);
    }
    CHECK(S_MixerSetPan(m, voice, 0.5f) == MOTECH_OK);
    CHECK(S_MixerMix(m, buf, 735) == 735);
    CHECK(largest_step(buf, 735, &last) <= 16000 / 128 + 2 && abs(last - 8000) <= 1);
    CHECK(S_MixerRelease(m, voice, 0) == MOTECH_OK);
    CHECK(S_MixerVoiceActive(m, voice));
    CHECK(S_MixerMix(m, buf, 735) == 735);
    CHECK(largest_step(buf, 735, &last) <= 8000 / 100 && last == 0);
    CHECK(!S_MixerVoiceActive(m, voice));
    CHECK(S_MixerRelease(m, voice, 0) == MOTECH_ERR_NOT_FOUND);
    S_MixerDestroy(m);
}

/**
 * A stopped voice gives its id and its slot back at once and fades beside the others over its own release time, and its
 * sound is borrowed until that is over. One that no one heard yet ends in silence.
 *
 * @param volume The master volume cvar, at 1.
 * @param music The music volume cvar.
 */
static void check_stop_fades(const MoTechCvar *volume, const MoTechCvar *music)
{
    static int16_t flat[256];
    for (size_t i = 0; i < 256; i++)
        flat[i] = 16000;
    const MoTechPcm pcm = {flat, 256, 1, 22050};
    static const uint32_t releases[] = {0, 20'000};
    static const size_t lasts[] = {110, 441}; /* frames: 5 ms when no release is named, else what it says */
    for (size_t i = 0; i < 2; i++) {
        const MoTechPlayDesc desc = {
            .pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true, .release_us = releases[i]};
        S_Mixer *m = test_mixer(22050, volume, music);
        CHECK(m != nullptr && !S_MixerBorrows(m) && !S_MixerBorrows(nullptr));
        const int unheard = S_MixerPlay(m, &desc);
        CHECK(unheard > 0 && S_MixerStop(m, unheard) == MOTECH_OK && S_MixerBorrows(m));
        int16_t buf[2 * 735];
        int last = 0;
        CHECK(S_MixerMix(m, buf, 735) == 735 && largest_step(buf, 735, &last) == 0 && !S_MixerBorrows(m));

        const int voice = S_MixerPlay(m, &desc);
        CHECK(voice > unheard && S_MixerMix(m, buf, 128) == 128);
        last = buf[254];
        CHECK(last == 16000 && S_MixerStop(m, voice) == MOTECH_OK);
        CHECK(!S_MixerVoiceActive(m, voice) && S_MixerActiveVoices(m) == 0 && S_MixerBorrows(m));
        CHECK(S_MixerStop(m, voice) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_MixerMix(m, buf, lasts[i] - 1) == (int)lasts[i] - 1 && S_MixerBorrows(m));
        CHECK(largest_step(buf, lasts[i] - 1, &last) <= 16000 / 40);
        CHECK(last > 0 || i == 1); /* a named release is under one step by then */
        CHECK(S_MixerMix(m, buf, 2) == 2 && buf[2] == 0 && !S_MixerBorrows(m));
        S_MixerDestroy(m);
    }
}

/**
 * A looped sample repeats only its loop: its attack sounds once. A voice that wrapped at the end of the file replayed the
 * attack and the tail on every turn.
 *
 * @param volume The master volume cvar, at 1.
 * @param music The music volume cvar.
 */
static void check_loop_region(const MoTechCvar *volume, const MoTechCvar *music)
{
    static int16_t sound[300];
    for (size_t i = 0; i < 300; i++)
        sound[i] = (int16_t)(i < 100 ? 1000 : (i < 200 ? 2000 : 3000));
    const MoTechPcm pcm = {sound, 300, 1, 22050};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    S_Mixer *m = test_mixer(22050, volume, music);
    CHECK(m != nullptr);
    CHECK(S_MixerStart(m, &desc, &(S_VoiceStart){.loop_start = 200, .loop_end = 100, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_MixerStart(m, &desc, &(S_VoiceStart){.loop_start = 0, .loop_end = 301, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_MixerStart(m, &desc, &(S_VoiceStart){.loop_start = 100, .loop_end = 200, .pitch = 1.0f}) > 0);
    static int16_t buf[2 * 1000];
    CHECK(S_MixerMix(m, buf, 1000) == 1000);
    CHECK(buf[(size_t)2 * 50] == 1000);
    for (size_t i = 100; i < 1000; i++)
        CHECK(buf[2 * i] == 2000);
    S_MixerDestroy(m);
}

/**
 * The effect mix moves sound effects from the direct mix to the echo and leaves the music gain alone. The game once set the
 * music gain with this level, and a player who stood outside every marked surface heard no music at all.
 *
 * @param cvars The registry of the volumes.
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 */
static void check_effect_mix(MoTechCvarRegistry *cvars, const MoTechCvar *volume, const MoTechCvar *music)
{
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1") == MOTECH_OK);
    S_MidiBank *bank = bank_make();
    static int16_t dry[2 * 4096], level[2 * 4096];
    for (int pass = 0; pass < 2; pass++) {
        S_Mixer *m = test_mixer(22050, volume, music);
        CHECK(m != nullptr);
        S_MidiSong *song = nullptr;
        CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
        S_MidiSongSetBank(song, bank);
        CHECK(S_MixerMusicPlay(m, song, 1.0f, true, 0) == MOTECH_OK);
        CHECK(S_MixerSetEffect(m, pass == 0 ? 0.0f : 1.0f) == MOTECH_OK);
        CHECK(S_MixerMix(m, pass == 0 ? dry : level, 4096) == 4096);
        S_MixerDestroy(m);
    }
    CHECK(memcmp(dry, level, sizeof dry) == 0);
    S_MidiBankFree(bank);

    static int16_t click[64];
    for (size_t i = 0; i < 64; i++)
        click[i] = 20000;
    const MoTechPcm pcm = {click, 64, 1, 22050};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    S_Mixer *m = test_mixer(22050, volume, music);
    CHECK(m != nullptr);
    CHECK(S_MixerSetEffect(m, 1.5f) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetEffect(m, 1.0f) == MOTECH_OK);
    CHECK(S_MixerPlay(m, &desc) > 0);
    static int16_t echo[2 * 22050];
    CHECK(S_MixerMix(m, echo, 22050) == 22050);
    /* the first section answers after its 160 samples, once the sound itself is over, and the tail dies away */
    double early = 0.0, middle = 0.0, late = 0.0;
    for (size_t i = 0; i < 22050; i++) {
        const double s = fabs((double)echo[2 * i]);
        if (i < 160)
            early += s;
        else if (i < 11025)
            middle += s;
        else
            late += s;
    }
    CHECK(early == 0.0 && middle > 0.0 && late < middle);
    S_MixerDestroy(m);
}

/**
 * A song that follows another waits for its fade, starts at its own gain, and a fade never changes that gain.
 *
 * @param volume The master volume cvar, at 1.
 * @param music The music volume cvar, at 1.
 */
static void check_song_change(const MoTechCvar *volume, const MoTechCvar *music)
{
    S_MidiBank *bank = bank_make();
    S_Mixer *m = test_mixer(22050, volume, music);
    CHECK(m != nullptr);
    S_MidiSong *song[2] = {nullptr, nullptr};
    for (size_t i = 0; i < 2; i++) {
        CHECK(S_MidiParse(SONG, sizeof SONG, &song[i]) == MOTECH_OK);
        S_MidiSongSetBank(song[i], bank);
    }
    static int16_t buf[2 * 2205]; /* a tenth of a second */
    int peak[4] = {0};
    CHECK(S_MixerMusicPlay(m, song[0], 1.0f, true, 0) == MOTECH_OK);
    for (int step = 0; step < 4; step++) {
        if (step == 1)
            CHECK(S_MixerMusicPlay(m, song[1], 0.36f, true, 100) == MOTECH_OK);
        if (step == 3) {
            CHECK(S_MixerMusicFade(m, 0.5f, 0) == MOTECH_OK);
            CHECK(S_MixerMusicFade(m, 1.0f, 0) == MOTECH_OK);
        }
        CHECK(S_MixerMix(m, buf, 2205) == 2205);
        /* the last fifth of each step: the fade of step 1 is nearly over there */
        for (size_t i = 1800; i < 2205; i++)
            peak[step] = abs(buf[2 * i]) > peak[step] ? abs(buf[2 * i]) : peak[step];
    }
    CHECK(peak[0] > 4000);
    CHECK(peak[1] < peak[0] / 4);
    CHECK(abs(peak[2] - peak[0] * 36 / 100) < peak[0] / 50);
    CHECK(abs(peak[3] - peak[2]) < peak[0] / 50);
    S_MixerDestroy(m);
    S_MidiBankFree(bank);
}

constexpr size_t LEAD = 4096;    /* frames of the first song before the next one is asked for */
constexpr size_t TAIL = 8192;    /* frames rendered from that request on */
/* A song fades over whole frames, and the next one takes the frame where it reaches silence. */
constexpr size_t HANDOVER = 2204; /* 100 ms at 22050 Hz are 2205 frames */
constexpr size_t SHORTEST = 110;  /* 5 ms are 111 frames */

/**
 * Parses the test song at another key.
 *
 * @param bank The bank.
 * @param key The key of its one held note.
 * @return The song.
 */
static S_MidiSong *song_at(S_MidiBank *bank, uint8_t key)
{
    uint8_t bytes[sizeof SONG];
    memcpy(bytes, SONG, sizeof SONG);
    bytes[31] = key; /* the note on */
    bytes[36] = key; /* the note off */
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(bytes, sizeof bytes, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    return song;
}

/**
 * Renders one song alone.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 * @param bank The bank.
 * @param key The key of the song.
 * @param out Receives LEAD + TAIL frames.
 */
static void render_alone(const MoTechCvar *volume, const MoTechCvar *music, S_MidiBank *bank, uint8_t key, int16_t *out)
{
    S_Mixer *m = test_mixer(22050, volume, music);
    CHECK(m != nullptr);
    CHECK(S_MixerMusicPlay(m, song_at(bank, key), 1.0f, true, 0) == MOTECH_OK);
    CHECK(S_MixerMix(m, out, LEAD + TAIL) == (int)(LEAD + TAIL));
    S_MixerDestroy(m);
}

/**
 * One song sounds at a time: songs asked for together leave only the last, and a song that follows another starts at its
 * first frame once the old one is silent, after the shortest fade or a longer one, without ever adding them.
 *
 * @param volume The master volume cvar, at 1.
 * @param music The music volume cvar, at 1.
 */
static void check_one_song(const MoTechCvar *volume, const MoTechCvar *music)
{
    S_MidiBank *bank = bank_make();
    static int16_t first[2 * (LEAD + TAIL)], second[2 * (LEAD + TAIL)], third[2 * (LEAD + TAIL)], out[2 * (LEAD + TAIL)];
    render_alone(volume, music, bank, 60, first);
    render_alone(volume, music, bank, 67, second);
    render_alone(volume, music, bank, 72, third);
    CHECK(memcmp(first, second, sizeof first) != 0 && memcmp(second, third, sizeof second) != 0);

    S_Mixer *m = test_mixer(22050, volume, music);
    CHECK(m != nullptr);
    for (uint8_t i = 0; i < 3; i++)
        CHECK(S_MixerMusicPlay(m, song_at(bank, (uint8_t[]){60, 67, 72}[i]), 1.0f, true, 0) == MOTECH_OK);
    CHECK(S_MixerMix(m, out, LEAD + TAIL) == (int)(LEAD + TAIL));
    CHECK(memcmp(out, third, sizeof out) == 0);
    S_MixerDestroy(m);

    m = test_mixer(22050, volume, music);
    CHECK(m != nullptr);
    CHECK(S_MixerMusicPlay(m, song_at(bank, 60), 1.0f, true, 0) == MOTECH_OK);
    CHECK(S_MixerMix(m, out, LEAD) == (int)LEAD);
    CHECK(S_MixerMusicPlay(m, song_at(bank, 67), 1.0f, true, 0) == MOTECH_OK);
    CHECK(S_MixerMix(m, out + 2 * LEAD, TAIL) == (int)TAIL);
    CHECK(memcmp(out, first, 2 * LEAD * sizeof out[0]) == 0);
    for (size_t i = 2 * LEAD; i < 2 * (LEAD + SHORTEST); i++)
        CHECK(abs(out[i]) <= abs(first[i]));
    CHECK(memcmp(out + 2 * (LEAD + SHORTEST), second, 2 * (TAIL - SHORTEST) * sizeof out[0]) == 0);
    S_MixerDestroy(m);

    /* two requests during one fade: the song asked for in between is never heard */
    m = test_mixer(22050, volume, music);
    CHECK(m != nullptr);
    CHECK(S_MixerMusicPlay(m, song_at(bank, 60), 1.0f, true, 0) == MOTECH_OK);
    CHECK(S_MixerMix(m, out, LEAD) == (int)LEAD);
    CHECK(S_MixerMusicPlay(m, song_at(bank, 67), 1.0f, true, 100) == MOTECH_OK);
    CHECK(S_MixerMusicPlay(m, song_at(bank, 72), 1.0f, true, 100) == MOTECH_OK);
    CHECK(S_MixerMix(m, out + 2 * LEAD, TAIL) == (int)TAIL);
    for (size_t i = 2 * LEAD; i < 2 * (LEAD + HANDOVER); i++)
        CHECK(abs(out[i]) <= abs(first[i]));
    CHECK(memcmp(out + 2 * (LEAD + HANDOVER), third, 2 * (TAIL - HANDOVER) * sizeof out[0]) == 0);
    CHECK(S_MixerMusicDrain(m) == MOTECH_OK);
    S_MixerDestroy(m);
    S_MidiBankFree(bank);
}

/**
 * Mixes frames and drops them.
 *
 * @param mixer The mixer.
 * @param frames The frame count.
 */
static void skip_frames(S_Mixer *mixer, size_t frames)
{
    static int16_t out[2 * 4096];
    while (frames > 0) {
        const size_t n = frames < 4096 ? frames : 4096;
        CHECK(S_MixerMix(mixer, out, n) == (int)n);
        frames -= n;
    }
}

/**
 * Proves a one shot lives through one frame less than its length and frees its slot with its last frame.
 *
 * @param mixer The mixer, with no other voice.
 * @param voice The voice id.
 * @param frames The output frames the voice still has.
 */
static void check_ends_after(S_Mixer *mixer, int voice, size_t frames)
{
    skip_frames(mixer, frames - 1);
    CHECK(S_MixerVoiceActive(mixer, voice));
    CHECK(S_MixerActiveVoices(mixer) == 1);
    skip_frames(mixer, 1);
    CHECK(!S_MixerVoiceActive(mixer, voice));
    CHECK(S_MixerActiveVoices(mixer) == 0);
}

/**
 * A pitch so small that its step would round to 0 plays at the lowest pitch, eight octaves down, so its one shot ends
 * and frees its slot. A pitch that is not a positive number is refused and leaves the voice as it was, and a huge pitch
 * ends the voice at once.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 */
static void check_pitch_range(const MoTechCvar *volume, const MoTechCvar *music)
{
    static int16_t sound[64] = {1000};
    const MoTechPcm pcm = {sound, 64, 1, 48000};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    constexpr size_t LOWEST = (size_t)64 * 256; /* the output frames at the lowest pitch */
    static const struct {
        float pitch;
        size_t frames; /* the output frames the 64 source frames last */
    } cases[] = {
        {FLT_TRUE_MIN, LOWEST},    {FLT_MIN, LOWEST},         {1e-30f, LOWEST},              {1e-10f, LOWEST},
        {1.0f / 512.0f, LOWEST},   {1.0f / 256.0f, LOWEST},   {1.0f / 128.0f, LOWEST / 2},   {1.0f, 64},
        {65536.0f, 1},             {1e30f, 1},                {FLT_MAX, 1},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        S_Mixer *m = test_mixer(48000, volume, music);
        CHECK(m != nullptr);
        const int voice = S_MixerPlay(m, &desc);
        CHECK(voice > 0);
        CHECK(S_MixerSetPitch(m, voice, cases[i].pitch) == MOTECH_OK);
        check_ends_after(m, voice, cases[i].frames);
        S_MixerDestroy(m);
    }

    static const float refused[] = {0.0f, -0.0f, -FLT_TRUE_MIN, -1e-30f, -1.0f, -1e30f, NAN, INFINITY, -INFINITY};
    S_Mixer *m = test_mixer(48000, volume, music);
    CHECK(m != nullptr);
    const int voice = S_MixerPlay(m, &desc);
    CHECK(voice > 0);
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; i++)
        CHECK(S_MixerSetPitch(m, voice, refused[i]) == MOTECH_ERR_INVALID);
    check_ends_after(m, voice, 64);
    S_MixerDestroy(m);

    /* every slot taken by a tiny pitch comes back */
    m = test_mixer(48000, volume, music);
    CHECK(m != nullptr);
    static int16_t many[MOTECH_AUDIO_MAX_VOICES][4];
    static MoTechPcm each[MOTECH_AUDIO_MAX_VOICES]; /* distinct sounds, which the restart guard lets through */
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++) {
        each[i] = (MoTechPcm){many[i], 4, 1, 48000};
        const MoTechPlayDesc one = {.pcm = &each[i], .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
        const int id = S_MixerPlay(m, &one);
        CHECK(id > 0);
        CHECK(S_MixerSetPitch(m, id, 1e-30f) == MOTECH_OK);
    }
    const MoTechPlayDesc quieter = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 0.5f};
    CHECK(S_MixerPlay(m, &quieter) == MOTECH_ERR_FULL);
    skip_frames(m, (size_t)4 * 256);
    CHECK(S_MixerActiveVoices(m) == 0);
    CHECK(S_MixerPlay(m, &desc) > 0);
    S_MixerDestroy(m);
}

/**
 * Gains and pans far outside their range are held inside it, and ones that are not finite are refused.
 *
 * @param volume The master volume cvar, at 1.
 * @param music The music volume cvar.
 */
static void check_gain_pan_range(const MoTechCvar *volume, const MoTechCvar *music)
{
    static int16_t flat[64];
    for (size_t i = 0; i < 64; i++)
        flat[i] = 8000;
    const MoTechPcm pcm = {flat, 64, 1, 48000};
    static const struct {
        float gain, pan;
        int left, right;
    } cases[] = {
        {1e30f, 0.0f, 8000, 8000},   {FLT_MAX, 0.0f, 8000, 8000}, {-1e30f, 0.0f, 0, 0},    {-1.0f, 0.0f, 0, 0},
        {FLT_TRUE_MIN, 0.0f, 0, 0},  {1e-30f, 0.0f, 0, 0},        {0.0f, 0.0f, 0, 0},      {1.0f, 1e30f, 0, 8000},
        {1.0f, -1e30f, 8000, 0},     {1.0f, FLT_MAX, 0, 8000},    {1.0f, 1e-30f, 8000, 8000},
        {1.0f, -FLT_TRUE_MIN, 8000, 8000},
    };
    int16_t out[2 * 128];
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        S_Mixer *m = test_mixer(48000, volume, music);
        CHECK(m != nullptr);
        /* once as the voice starts and once as later changes, after their glide */
        const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = cases[i].gain, .pan = cases[i].pan, .loop = true};
        CHECK(S_MixerPlay(m, &desc) > 0);
        CHECK(S_MixerMix(m, out, 128) == 128);
        CHECK(out[200] == cases[i].left && out[201] == cases[i].right);
        S_MixerDestroy(m);
        m = test_mixer(48000, volume, music);
        CHECK(m != nullptr);
        const MoTechPlayDesc plain = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 0.5f, .loop = true};
        const int voice = S_MixerPlay(m, &plain);
        CHECK(voice > 0);
        CHECK(S_MixerMix(m, out, 128) == 128);
        CHECK(S_MixerSetGain(m, voice, cases[i].gain) == MOTECH_OK);
        CHECK(S_MixerSetPan(m, voice, cases[i].pan) == MOTECH_OK);
        CHECK(S_MixerMix(m, out, 128) == 128);
        CHECK(out[200] == cases[i].left && out[201] == cases[i].right);
        S_MixerDestroy(m);
    }

    static const float refused[] = {NAN, INFINITY, -INFINITY};
    S_Mixer *m = test_mixer(48000, volume, music);
    CHECK(m != nullptr);
    const MoTechPlayDesc plain = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    const int voice = S_MixerPlay(m, &plain);
    CHECK(voice > 0);
    for (size_t i = 0; i < 3; i++) {
        const MoTechPlayDesc bad_gain = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = refused[i], .loop = true};
        const MoTechPlayDesc bad_pan = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .pan = refused[i], .loop = true};
        CHECK(S_MixerPlay(m, &bad_gain) == MOTECH_ERR_INVALID);
        CHECK(S_MixerPlay(m, &bad_pan) == MOTECH_ERR_INVALID);
        CHECK(S_MixerSetGain(m, voice, refused[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerSetPan(m, voice, refused[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerSetEffect(m, refused[i]) == MOTECH_ERR_INVALID);
        CHECK(S_MixerMusicFade(m, refused[i], 0) == MOTECH_ERR_INVALID);
    }
    CHECK(S_MixerActiveVoices(m) == 1);
    CHECK(S_MixerMix(m, out, 128) == 128);
    CHECK(out[200] == 8000 && out[201] == 8000);
    S_MixerDestroy(m);
}

/**
 * A sound with no frames, an empty loop, or a size or rate past the limits is refused and takes no slot. A sound of one
 * frame plays, ends and loops.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 */
static void check_sound_bounds(const MoTechCvar *volume, const MoTechCvar *music)
{
    static int16_t one[2] = {1000, 1000};
    static const MoTechPcm bad[] = {
        {one, 0, 1, 48000},        {nullptr, 1, 1, 48000},  {one, 1, 0, 48000},          {one, 1, 3, 48000},
        {one, 1, 1, 0},            {one, 1, 1, 768001},     {one, 1, 1, UINT32_MAX},     {one, 1u << 30u, 1, 48000},
        {one, UINT32_MAX, 1, 48000},
    };
    S_Mixer *m = test_mixer(48000, volume, music);
    CHECK(m != nullptr);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        for (int loop = 0; loop < 2; loop++) {
            const MoTechPlayDesc desc = {.pcm = &bad[i], .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = loop != 0};
            CHECK(S_MixerPlay(m, &desc) == MOTECH_ERR_INVALID);
            CHECK(S_MixerStart(m, &desc, &(S_VoiceStart){.loop_start = 0, .loop_end = 1, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
        }
    const MoTechPcm pcm = {one, 1, 2, 48000};
    const MoTechPlayDesc looped = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    CHECK(S_MixerStart(m, &looped, &(S_VoiceStart){.loop_start = 0, .loop_end = 0, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_MixerStart(m, &looped, &(S_VoiceStart){.loop_start = 1, .loop_end = 1, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_MixerStart(m, &looped, &(S_VoiceStart){.loop_start = UINT32_MAX, .loop_end = 1, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_MixerActiveVoices(m) == 0);
    CHECK(S_MixerMix(m, nullptr, 0) == 0);
    CHECK(S_MixerMix(m, nullptr, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(m, one, (size_t)INT_MAX + 1u) == MOTECH_ERR_INVALID);

    /* a one shot does not read its loop points */
    const MoTechPlayDesc once = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
    const int voice = S_MixerStart(m, &once, &(S_VoiceStart){.loop_start = UINT32_MAX, .loop_end = 0, .pitch = 1.0f});
    CHECK(voice > 0);
    check_ends_after(m, voice, 1);

    static const float pitches[] = {1e-30f, 1.0f, 1.5f, 1e30f};
    for (size_t i = 0; i < sizeof pitches / sizeof pitches[0]; i++) {
        const int loop = S_MixerPlay(m, &looped);
        CHECK(loop > 0);
        CHECK(S_MixerSetPitch(m, loop, pitches[i]) == MOTECH_OK);
        int16_t out[2 * 512];
        CHECK(S_MixerMix(m, out, 512) == 512);
        for (size_t s = 0; s < 1024; s++)
            CHECK(out[s] == 1000);
        CHECK(S_MixerStop(m, loop) == MOTECH_OK);
        skip_frames(m, 240); /* it fades for 5 ms */
    }
    S_MixerDestroy(m);
}

/**
 * At the lowest and highest output and source rates a one shot lasts as long as its step says, at the lowest pitch too.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 */
static void check_extreme_rates(const MoTechCvar *volume, const MoTechCvar *music)
{
    CHECK(test_mixer(0, volume, music) == nullptr);
    CHECK(test_mixer(37, volume, music) == nullptr);
    CHECK(test_mixer(984, volume, music) == nullptr);
    CHECK(test_mixer(7999, volume, music) == nullptr);
    CHECK(test_mixer(192001, volume, music) == nullptr);
    CHECK(test_mixer(UINT32_MAX, volume, music) == nullptr);
    static int16_t sound[4] = {1000, 1000, 1000, 1000};
    static const struct {
        uint32_t out_rate, source_rate;
        float pitch;
        size_t frames; /* the output frames one source frame lasts, rounded up */
    } cases[] = {
        {8000, 37, 1e-30f, 55352},  {192000, 984, 1e-30f, 49952}, {8000, 768000, 1e-30f, 3},
        {192000, 1, 65536.0f, 3},   {8000, 1, 256.0f, 32},        {8000, 768000, 1.0f, 1},
        {192000, 768000, 1e30f, 1},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const MoTechPcm pcm = {sound, 1, 1, cases[i].source_rate};
        const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f};
        S_Mixer *m = test_mixer(cases[i].out_rate, volume, music);
        CHECK(m != nullptr);
        const int voice = S_MixerPlay(m, &desc);
        CHECK(voice > 0);
        CHECK(S_MixerSetPitch(m, voice, cases[i].pitch) == MOTECH_OK);
        check_ends_after(m, voice, cases[i].frames);
        S_MixerDestroy(m);
    }
}

/**
 * Pulls of 37 and of 984 frames mix the same samples as one pull, with voices at tiny, plain and huge pitch.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 */
static void check_pull_cadence(const MoTechCvar *volume, const MoTechCvar *music)
{
    constexpr size_t FRAMES = (size_t)37 * 984;
    static int16_t ramp[500];
    for (size_t i = 0; i < 500; i++)
        ramp[i] = (int16_t)(i * 40);
    static const MoTechPcm pcm[3] = {{ramp, 500, 1, 22050}, {ramp, 499, 1, 984}, {ramp, 250, 2, 37}};
    static const float pitches[3] = {1e-30f, 1.37f, 1e30f};
    static const size_t pulls[] = {FRAMES, 37, 984};
    static int16_t out[3][FRAMES * 2u];
    for (size_t p = 0; p < 3; p++) {
        S_Mixer *m = test_mixer(48000, volume, music);
        CHECK(m != nullptr);
        CHECK(S_MixerSetEffect(m, 0.5f) == MOTECH_OK);
        for (size_t i = 0; i < 3; i++) {
            const MoTechPlayDesc desc = {.pcm = &pcm[i], .audio_class = MOTECH_AUDIO_SFX, .gain = 0.3f, .loop = i == 1};
            const int voice = S_MixerPlay(m, &desc);
            CHECK(voice > 0);
            CHECK(S_MixerSetPitch(m, voice, pitches[i]) == MOTECH_OK);
        }
        for (size_t done = 0; done < FRAMES; done += pulls[p])
            CHECK(S_MixerMix(m, out[p] + done * 2u, pulls[p]) == (int)pulls[p]);
        CHECK(S_MixerActiveVoices(m) == 2); /* the slow one shot and the loop, the fast one shot has ended */
        S_MixerDestroy(m);
    }
    CHECK(memcmp(out[0], out[1], sizeof out[0]) == 0);
    CHECK(memcmp(out[0], out[2], sizeof out[0]) == 0);
}

/**
 * Checks that a gain of 0 glides to silence and that a menu cue stays out of the arena reverb.
 */
static void mute_glide_and_dry_menu(void)
{
    static int16_t level[2048];
    for (size_t i = 0; i < 2048; i++)
        level[i] = 1000;
    const MoTechPcm pcm = {.samples = level, .frames = 2048, .sample_rate = 22050, .channels = 1};
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    const MoTechCvar *full = motech_cvar_register(registry, "s_glidefull", "1", 0);
    S_Mixer *m = test_mixer(22050, full, full);
    CHECK(m != nullptr && full != nullptr);
    CHECK(S_MixerSetEffect(m, 1.0f) == MOTECH_OK);
    const MoTechPlayDesc menu = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_UI, .gain = 1.0f, .loop = true};
    const int voice = S_MixerPlay(m, &menu);
    CHECK(voice > 0);
    constexpr size_t SAMPLES = 512;
    int16_t out[SAMPLES];
    CHECK(S_MixerMix(m, out, 256) == 256);
    for (size_t i = 0; i < SAMPLES; i++)
        CHECK(out[i] == 1000); /* dry at a full effect mix */
    CHECK(S_MixerGlideGain(m, voice, 0.0f) == MOTECH_OK);
    CHECK(S_MixerMix(m, out, 256) == 256);
    CHECK(out[0] > 900 && out[64] > 0 && out[64] < 1000 && out[256] == 0); /* frames 0, 32 and 128 */
    for (size_t i = 2; i < SAMPLES; i += 2)
        CHECK(out[i] <= out[i - 2]);
    CHECK(S_MixerSetGain(m, voice, 1.0f) == MOTECH_OK);
    CHECK(S_MixerMix(m, out, 256) == 256);
    CHECK(S_MixerSetGain(m, voice, 0.0f) == MOTECH_OK);
    CHECK(S_MixerMix(m, out, 256) == 256);
    CHECK(out[0] == 0); /* the table call cuts, as the MoTech audio contract asks */
    S_MixerDestroy(m);
    motech_cvar_registry_destroy(registry);
}

/**
 * Runs the mixer checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    mute_glide_and_dry_menu();
    check_music_pcm_at_default_volumes();
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    const MoTechCvar *volume =
        motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, S_MIXER_DEFAULT_VOLUME, MOTECH_CVAR_ARCHIVE);
    const MoTechCvar *music =
        motech_cvar_register(cvars, MOTECH_CVAR_S_MUSICVOLUME, S_MIXER_DEFAULT_MUSIC_VOLUME, MOTECH_CVAR_ARCHIVE);
    const MoTechCvar *sfx =
        motech_cvar_register(cvars, MOTECH_CVAR_S_SFXVOLUME, S_MIXER_DEFAULT_SFX_VOLUME, MOTECH_CVAR_ARCHIVE);
    const MoTechCvar *voice =
        motech_cvar_register(cvars, MOTECH_CVAR_S_VOICEVOLUME, S_MIXER_DEFAULT_VOICE_VOLUME, MOTECH_CVAR_ARCHIVE);
    CHECK(volume && sfx && music && voice);
    const S_MixerVolumes volumes = {volume, sfx, music, voice};
    CHECK(S_MixerCreate(100, &volumes, MOTECH_AUDIO_MAX_VOICES) == nullptr);
    CHECK(S_MixerCreate(48000, &(S_MixerVolumes){nullptr, sfx, music, voice}, MOTECH_AUDIO_MAX_VOICES) == nullptr);
    CHECK(S_MixerCreate(48000, &(S_MixerVolumes){volume, nullptr, music, voice}, MOTECH_AUDIO_MAX_VOICES) == nullptr);
    CHECK(S_MixerCreate(48000, &(S_MixerVolumes){volume, sfx, music, nullptr}, MOTECH_AUDIO_MAX_VOICES) == nullptr);
    CHECK(S_MixerCreate(48000, nullptr, MOTECH_AUDIO_MAX_VOICES) == nullptr);
    CHECK(S_MixerCreate(48000, &volumes, 0) == nullptr);
    check_class_volumes(cvars, &volumes);
    S_Mixer *mixer = S_MixerCreate(48000, &volumes, MOTECH_AUDIO_MAX_VOICES);
    CHECK(mixer != nullptr);

    const MoTechAudioApi api = {mixer, t_play, t_stop, t_gain, t_mix, t_hold};
    MoTechConformance report;
    motech_conformance_init(&report, nullptr, nullptr);
    CHECK(motech_conformance_audio(&report, &api, cvars) == MOTECH_OK);
    CHECK(report.failed == 0);
    CHECK(S_MixerActiveVoices(mixer) == 0);
    check_gameplay_hold(mixer);

    /* every voice slot fills and the next play is refused */
    static int16_t tone[64] = {1000};
    const MoTechPcm pcm = {tone, 64, 1, 48000};
    const MoTechPlayDesc desc = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 1.0f, .loop = true};
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++)
        CHECK(S_MixerPlay(mixer, &desc) > 0);
    const MoTechPlayDesc fainter = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 0.5f, .loop = true};
    CHECK(S_MixerPlay(mixer, &fainter) == MOTECH_ERR_FULL);
    CHECK(S_MixerActiveVoices(mixer) == MOTECH_AUDIO_MAX_VOICES);

    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_VOLUME, "1") == MOTECH_OK);
    check_resample_images(volume, music);
    check_limiter(volume, music);
    check_buses(volume, music);
    check_restart_guard(volume, music);
    check_no_clicks(volume, music);
    check_stop_fades(volume, music);
    check_loop_region(volume, music);
    check_effect_mix(cvars, volume, music);
    check_song_change(volume, music);
    check_one_song(volume, music);
    check_pitch_range(volume, music);
    check_gain_pan_range(volume, music);
    check_sound_bounds(volume, music);
    check_extreme_rates(volume, music);
    check_pull_cadence(volume, music);

    /* music is silent at music volume 0 and heard at 1 */
    S_Mixer *songs = test_mixer(48000, volume, music);
    CHECK(songs != nullptr);
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    /* a song with no instrument bank is refused and the caller keeps it */
    CHECK(S_MixerMusicPlay(songs, song, 1.0f, false, 0) == MOTECH_ERR_CONTRACT);
    S_MidiBank *bank = bank_make();
    S_MidiSongSetBank(song, bank);
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_VOLUME, "1") == MOTECH_OK);
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1") == MOTECH_OK);
    CHECK(S_MixerMusicPlay(songs, song, 1.0f, false, 0) == MOTECH_OK);
    CHECK(audible(songs));
    CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0") == MOTECH_OK);
    CHECK(audible(songs)); /* the audio side hears a volume once the game thread hands it over */
    S_MixerReadVolumes(songs);
    S_MixerReadVolumes(nullptr);
    skip_frames(songs, 256); /* the song glides to silence */
    CHECK(!audible(songs));
    CHECK(S_MixerMusicStop(songs) == MOTECH_OK);
    CHECK(!audible(songs));

    S_MixerDestroy(songs);
    S_MidiBankFree(bank);
    S_MixerDestroy(mixer);
    motech_cvar_registry_destroy(cvars);
    return 0;
}
