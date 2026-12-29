/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the mixer's pull cadence: a consumer that pulls 984 or 37 times a second, or all at once, gets the
 * same frames, through voices, a song, its fades and the effect bus.
 */
#include <stdint.h>

#include "../../../tests/test_matrix.h"
#include "audio/s_mixer.h"
#include "check.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "test_bank.h"
#include "test_mixer.h"

constexpr uint32_t RATE = 8000;
constexpr size_t FRAMES = 4000; /* half a second */
constexpr size_t CHANGE = 1501; /* the frame the second set of commands is posted at, on no chunk edge */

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
 * Mixes the frames from one mark to another as a consumer that wakes at a fixed rate does: each wake takes the frames due
 * since the last one.
 *
 * @param mixer The mixer.
 * @param out The whole interleaved run.
 * @param from The first frame.
 * @param to The frame after the last one.
 * @param hz The wakes a second, 0 for one pull of everything.
 */
static void pull(S_Mixer *mixer, int16_t *out, size_t from, size_t to, uint32_t hz)
{
    size_t done = from;
    for (uint64_t wake = 1; done < to; wake++) {
        size_t due = hz ? (size_t)(wake * RATE / hz) : to;
        due = due > to ? to : due;
        if (due <= done)
            continue;
        CHECK(S_MixerMix(mixer, out + done * 2u, due - done) == (int)(due - done));
        done = due;
    }
}

/**
 * Parses the song and binds the bank.
 *
 * @param bank The bank.
 * @return The song.
 */
static S_MidiSong *song_of(const S_MidiBank *bank)
{
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    return song;
}

/**
 * Plays one scripted run at a pull cadence.
 *
 * @param volume The master volume cvar.
 * @param music The music volume cvar.
 * @param bank The instruments.
 * @param hz The wakes a second, 0 for one pull between the command sets.
 * @param out Receives 2 * FRAMES samples.
 */
static void run(const MoTechCvar *volume, const MoTechCvar *music, const S_MidiBank *bank, uint32_t hz, int16_t *out)
{
    static int16_t wave[256];
    for (size_t i = 0; i < 256; i++)
        wave[i] = (int16_t)((int)(i % 32) * 500 - 8000);
    const MoTechPcm pcm = {wave, 256, 1, 11025};
    const MoTechPlayDesc loop = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 0.8f, .pan = -0.25f, .loop = true};
    const MoTechPlayDesc once = {.pcm = &pcm, .audio_class = MOTECH_AUDIO_SFX, .gain = 0.6f, .pan = 0.5f};
    S_Mixer *m = test_mixer(RATE, volume, music);
    CHECK(m != nullptr);
    const int voice = S_MixerPlay(m, &loop);
    CHECK(voice > 0);
    CHECK(S_MixerPlay(m, &once) > 0);
    CHECK(S_MixerSetEffect(m, 0.5f) == MOTECH_OK);
    CHECK(S_MixerMusicPlay(m, song_of(bank), 1.0f, true, 0) == MOTECH_OK);
    CHECK(S_MixerMusicFade(m, 0.25f, 120) == MOTECH_OK);
    pull(m, out, 0, CHANGE, hz);
    CHECK(S_MixerSetGain(m, voice, 0.3f) == MOTECH_OK);
    CHECK(S_MixerSetPitch(m, voice, 1.5f) == MOTECH_OK);
    CHECK(S_MixerMusicPlay(m, song_of(bank), 0.5f, true, 100) == MOTECH_OK);
    pull(m, out, CHANGE, FRAMES, hz);
    S_MixerDestroy(m);
}

/**
 * Runs the cadence checks.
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
    S_MidiBank *bank = bank_make();

    static int16_t whole[FRAMES * 2u];
    static int16_t paced[FRAMES * 2u];
    run(volume, music, bank, 0, whole);
    size_t heard = 0;
    for (size_t i = 0; i < FRAMES * 2u; i++)
        heard += whole[i] != 0;
    CHECK(heard > FRAMES);
    /* every rate of the matrix, 37 and 984 among them */
    for (size_t c = 0; c < TEST_MATRIX_RATE_COUNT; c++) {
        run(volume, music, bank, test_matrix_rates[c].hz, paced);
        for (size_t i = 0; i < FRAMES * 2u; i++)
            CHECK(paced[i] == whole[i]);
    }

    S_MidiBankFree(bank);
    motech_cvar_registry_destroy(cvars);
    return 0;
}
