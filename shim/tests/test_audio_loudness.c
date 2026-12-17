/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native sequence mixer is as loud as the Original audio ABI mix chain, and does not clip.
 * The reference below is the Original's integer arithmetic: libaudio __vsVol, the envelope squaring,
 * the equal power pan table and dry and wet amounts of env.c, and the Q15 multiplies of the RSP
 * envelope mixer. It is written out here from those rules and shares no code with the mixer. */
#include "../mixer/audio_players.h"
#include "../mixer/release_audio_bridge.h"

#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <string.h>

enum { RATE = 1000, HEADER = 68, FULL_SCALE_PCM = 32767 };

/* g_audioEqualPowerPanTable: 32767 * cos(i * pi / 2 / 127), rounded. */
static int eqpower(unsigned i)
{
    return (int)lround(32767.0 * cos(i * 1.5707963267948966 / 127.0));
}

/* The Original sequence player: tremolo (127 when unmodulated), velocity and envelope volume, then sample volume,
 * player volume and channel volume, as __vsVol combines them. */
static int original_note_volume(unsigned velocity, unsigned channel_volume)
{
    const unsigned tremolo = 127, envelope = 127, sample_volume = 127, player_volume = 32767;
    unsigned t1 = (tremolo * velocity * envelope) >> 6;
    unsigned t2 = (sample_volume * player_volume * channel_volume) >> 14;
    return (int)((t1 * t2) >> 15);
}

/* One output lane of the Original envelope mixer for a constant input of x (normalized), as a fraction of full scale. */
static double original_lane(unsigned velocity, unsigned channel_volume, unsigned pan, unsigned fx, bool right, bool wet)
{
    const int vol = original_note_volume(velocity, channel_volume);
    const int volume = (vol * vol) >> 15;
    const int lane = (volume * eqpower(right ? 127 - pan : pan)) >> 15;
    const int amount = wet ? eqpower(127 - fx) : eqpower(fx);
    return (double)lane / 32768.0 * amount / 32768.0;
}

static bool patch_for(const void *bank, unsigned program, unsigned channel,
                      unsigned key, unsigned velocity, AudioPatch *patch)
{
    (void)program; (void)channel; (void)key; (void)velocity;
    *patch = *(const AudioPatch *)bank;
    return true;
}

static void sequence(uint8_t *data, const uint8_t *track, size_t length)
{
    memset(data, 0, HEADER);
    data[3] = HEADER;
    data[67] = 100;
    memcpy(data + HEADER, track, length);
}

static int16_t constant[] = {16384, 16384};
static const MixerWave wave = {.pcm = constant, .count = 2, .loopEnd = 2, .loopCount = UINT32_MAX};

/* Plays one note and returns the first rendered stereo frame. */
static void note(AudioPlayerClock *clock, unsigned velocity, unsigned channel_volume, unsigned pan, float out[2])
{
    const uint8_t track[] = {
        0, 0xc0, 2,
        0, 0xb0, 7, (uint8_t)channel_volume,
        0, 0xb0, 10, (uint8_t)pan,
        0, 0x90, 60, (uint8_t)velocity, 100,
        100, 0xff, 0x2f
    };
    uint8_t data[HEADER + sizeof track];
    sequence(data, track, sizeof track);
    AudioPatch patch = {.wave = &wave, .gain = 1, .pitch = 1, .pan = 64, .attack_gain = 1, .decay = -1};
    AudioMusic music = {.select = patch_for, .bank = &patch};
    assert(audio_music_open(&music, data, sizeof data, false));
    audio_music_start(clock, &music);
    audio_music_service(clock, &music);
    mixer_synth_render(clock->synth, out, 1);
    audio_music_stop(clock, &music);
    for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++) audio_voice_clear(clock, &music.notes[i].voice);
    clock->now += 10;
}

static void close_to(double got, double want)
{
    /* The table and two Q15 truncations in env.c can differ by ~1.5 Q15 LSB (~0.00005) at low levels. */
    assert(fabs(got - want) <= 0.0004 * fabs(want) + 0.00005);
}

static void check_table(void)
{
    assert(eqpower(0) == 32767 && eqpower(1) == 32764 && eqpower(2) == 32757 && eqpower(3) == 32744);
    assert(eqpower(8) == 32607 && eqpower(127) == 0);
    for (unsigned fx = 0; fx < 128; fx++) {
        float dry, wet;
        release_audio_mix(fx, &dry, &wet);
        close_to(dry, eqpower(fx) / 32768.0);
        close_to(wet, eqpower(127 - fx) / 32768.0);
        /* Equal power split: a voice never gets louder by moving between the dry and wet bus. */
        assert(dry * dry + wet * wet <= 1.0001f);
    }
    assert(AUDIO_SEQUENCE_FULL_Q15 == original_note_volume(127, 127));
}

static void check_notes(AudioPlayerClock *clock)
{
    static const unsigned velocities[] = {127, 100, 64, 20, 1};
    static const unsigned channel_volumes[] = {127, 90, 40};
    static const unsigned pans[] = {0, 16, 64, 100, 127};
    for (unsigned v = 0; v < 5; v++)
        for (unsigned c = 0; c < 3; c++)
            for (unsigned p = 0; p < 5; p++) {
                float out[2];
                note(clock, velocities[v], channel_volumes[c], pans[p], out);
                const double input = 16384.0 / 32768.0;
                close_to(out[0], input * original_lane(velocities[v], channel_volumes[c], pans[p], 0, false, false));
                close_to(out[1], input * original_lane(velocities[v], channel_volumes[c], pans[p], 0, true, false));
                /* One note stays inside full scale at every pan. */
                assert(fabsf(out[0]) <= 1.0f && fabsf(out[1]) <= 1.0f);
            }
}

/* A full scale note, with everything at its top, is the Original's level, not louder. */
static void check_full_scale(AudioPlayerClock *clock)
{
    MixerWave loud = {.pcm = (int16_t[]){FULL_SCALE_PCM, FULL_SCALE_PCM}, .count = 2, .loopEnd = 2, .loopCount = UINT32_MAX};
    const uint8_t track[] = {0, 0xb0, 10, 0, 0, 0x90, 60, 127, 100, 100, 0xff, 0x2f};
    uint8_t data[HEADER + sizeof track];
    sequence(data, track, sizeof track);
    AudioPatch patch = {.wave = &loud, .gain = 1, .pitch = 1, .pan = 64, .attack_gain = 1, .decay = -1};
    AudioMusic music = {.select = patch_for, .bank = &patch};
    float out[2];
    assert(audio_music_open(&music, data, sizeof data, false));
    audio_music_start(clock, &music);
    audio_music_service(clock, &music);
    mixer_synth_render(clock->synth, out, 1);
    const double original = (double)original_lane(127, 127, 0, 0, false, false) * (FULL_SCALE_PCM / 32768.0);
    close_to(out[0], original);
    assert(out[0] < 0.93f && out[0] > 0.91f && out[1] == 0);
    audio_music_stop(clock, &music);
    for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++) audio_voice_clear(clock, &music.notes[i].voice);
    clock->now += 10;
}

int main(void)
{
    check_table();
    MixerSynth *synth = mixer_synth_create(1, 0, 0);
    assert(synth);
    MixerHandles *handles = mixer_handles_create(synth, 1, 0, 0);
    assert(handles);
    AudioPlayerClock clock = {.synth = synth, .handles = handles, .rate = RATE};
    check_notes(&clock);
    check_full_scale(&clock);
    mixer_handles_destroy(handles);
    mixer_synth_destroy(synth);
    return 0;
}
