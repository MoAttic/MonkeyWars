/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the MIDI parser and the sample bank player: a built in song parses, plays sampled instruments,
 * loops and stops, the bank loader refuses bad files, and bad songs are refused.
 */
#include <string.h>

#include "audio/s_midi.h"
#include "check.h"
#include "test_bank.h"

/* Format 0, division 96: tempo 500000, C4 on at tick 0, off at tick 96, end of track at tick 192. */
static const uint8_t SONG[] = {
    'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
    'M', 'T', 'r', 'k', 0, 0, 0, 19,
    0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20,
    0x00, 0x90, 60, 100,
    0x60, 0x80, 60, 0,
    0x60, 0xff, 0x2f, 0x00,
};
constexpr size_t SONG_NOTE_ON = 31;
constexpr size_t SONG_NOTE_OFF = 35;

/* The same song with a program change to instrument 1 before the note. */
static const uint8_t PROGRAM_SONG[] = {
    'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
    'M', 'T', 'r', 'k', 0, 0, 0, 22,
    0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20,
    0x00, 0xc0, 1,
    0x00, 0x90, 60, 100,
    0x60, 0x80, 60, 0,
    0x60, 0xff, 0x2f, 0x00,
};

/* The same song on the percussion channel, held for half a second. */
static const uint8_t DRUM_SONG[] = {
    'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
    'M', 'T', 'r', 'k', 0, 0, 0, 19,
    0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20,
    0x00, 0x99, 60, 100,
    0x60, 0x89, 60, 0,
    0x60, 0xff, 0x2f, 0x00,
};

constexpr size_t BLOCK = 4800; /* 0.1 second at 48000 Hz */

/**
 * Sums the absolute sample values of a block.
 *
 * @param acc The block.
 * @param count The sample count.
 * @return The sum.
 */
static int64_t energy(const int32_t *acc, size_t count)
{
    int64_t sum = 0;
    for (size_t i = 0; i < count; i++)
        sum += acc[i] < 0 ? -acc[i] : acc[i];
    return sum;
}

/**
 * Renders seconds of audio into a scratch block and drops it.
 *
 * @param player The player.
 * @param blocks The number of 0.1 second blocks.
 */
static void run_blocks(S_MidiPlayer *player, int blocks)
{
    static int32_t sink[2 * BLOCK];
    for (int i = 0; i < blocks; i++) {
        memset(sink, 0, sizeof sink);
        S_MidiRender(player, sink, BLOCK, 4096);
    }
}

/**
 * Renders one block and returns how often the left channel changes sign.
 *
 * @param player The player.
 * @param square_ratio Receives the mean square over the squared peak: a sine is 0.5, a sawtooth a third, a square 1.
 * @return The sign changes.
 */
static int crossings(S_MidiPlayer *player, double *square_ratio)
{
    static int32_t block[2 * BLOCK];
    memset(block, 0, sizeof block);
    S_MidiRender(player, block, BLOCK, 4096);
    int changes = 0;
    double squares = 0.0;
    double peak = 0.0;
    for (size_t i = 1; i < BLOCK; i++) {
        const int32_t a = block[2 * (i - 1)];
        const int32_t b = block[2 * i];
        if ((a < 0 && b >= 0) || (a >= 0 && b < 0))
            changes++;
        squares += (double)b * (double)b;
        if (fabs((double)b) > peak)
            peak = fabs((double)b);
    }
    *square_ratio = peak > 0.0 ? squares / (double)(BLOCK - 1) / (peak * peak) : 0.0;
    return changes;
}

/**
 * Plays a song to its second block and measures the pitch and the shape of what sounds.
 *
 * @param song The song.
 * @param changes Receives the sign changes of the second 0.1 second block.
 * @param ratio Receives the mean square over the squared peak.
 */
static void measure(const S_MidiSong *song, int *changes, double *ratio)
{
    S_MidiPlayer *player = S_MidiPlayerCreate(48000);
    CHECK(player != nullptr);
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    run_blocks(player, 1);
    *changes = crossings(player, ratio);
    S_MidiPlayerDestroy(player);
}

/**
 * Plays a song and tells whether a later block holds any sound.
 *
 * @param song The song.
 * @param skip The 0.1 second blocks to play before the one measured.
 * @return True when the measured block is not silent.
 */
static bool sounds_after(const S_MidiSong *song, int skip)
{
    static int32_t block[2 * BLOCK];
    S_MidiPlayer *player = S_MidiPlayerCreate(48000);
    CHECK(player != nullptr);
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    run_blocks(player, skip);
    memset(block, 0, sizeof block);
    S_MidiRender(player, block, BLOCK, 4096);
    S_MidiPlayerDestroy(player);
    return energy(block, 2 * BLOCK) > 0;
}

/**
 * Checks the WAV decoder over a hand made file.
 */
static void wav_checks(void)
{
    uint8_t wav[44 + 8 + 8 + 4] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0,
                                   1,   0,   0x22, 0x56, 0, 0, 0x44, 0xac, 0, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a', 8, 0, 0, 0};
    const int16_t want[4] = {1, -2, 300, -32768};
    for (size_t i = 0; i < 4; i++) {
        wav[44 + 2 * i] = (uint8_t)want[i];
        wav[44 + 2 * i + 1] = (uint8_t)((uint16_t)want[i] >> 8);
    }
    memcpy(wav + 52, "adpc", 4);
    wav[56] = 4;
    int16_t *pcm = nullptr;
    size_t frames = 0;
    uint32_t rate = 0;
    CHECK(S_MidiWavDecode(wav, sizeof wav, &pcm, &frames, &rate) == MOTECH_OK);
    CHECK(frames == 4 && pcm[0] == 1 && pcm[1] == -2 && pcm[2] == 300 && pcm[3] == -32768);
    CHECK(rate == 22050);
    free(pcm);
    uint8_t stereo[sizeof wav];
    memcpy(stereo, wav, sizeof wav);
    stereo[22] = 2;
    CHECK(S_MidiWavDecode(stereo, sizeof stereo, &pcm, &frames, &rate) == MOTECH_ERR_FORMAT);
    CHECK(pcm == nullptr);
    CHECK(S_MidiWavDecode(wav, 40, &pcm, &frames, &rate) == MOTECH_ERR_FORMAT);
    memcpy(stereo, wav, sizeof wav);
    stereo[40] = 99;
    CHECK(S_MidiWavDecode(stereo, sizeof stereo, &pcm, &frames, &rate) == MOTECH_ERR_FORMAT);
    /* a fmt chunk rate under 4000 Hz is refused, the bank never plays a sample at a made up rate */
    memcpy(stereo, wav, sizeof wav);
    stereo[24] = 0x10;
    stereo[25] = 0;
    CHECK(S_MidiWavDecode(stereo, sizeof stereo, &pcm, &frames, &rate) == MOTECH_ERR_FORMAT && rate == 0);
    CHECK(S_MidiWavDecode(nullptr, 4, &pcm, &frames, &rate) == MOTECH_ERR_INVALID);
    CHECK(S_MidiWavDecode(wav, sizeof wav, &pcm, &frames, nullptr) == MOTECH_ERR_INVALID);
}

/**
 * Checks the exact read step of a voice. The cartridge's synth runs at 22050 Hz and pitches a voice by its cents ratio
 * alone, so the root key reads 22050 samples for every 48000 output frames, 0.459375 a frame, whatever rate the bank's
 * own header names. The old step took the bank header's sampleRate instead: a bank naming 44100 played every note
 * exactly twice as high, one octave.
 */
static void pitch_checks(void)
{
    const uint64_t root = S_MidiPitchStep(22050, 48000, 0);
    CHECK(root == ((uint64_t)22050 << 32) / 48000);
    CHECK(fabs((double)root / 4294967296.0 - 22050.0 / 48000.0) < 1e-9);
    CHECK(S_MidiPitchStep(22050, 48000, 1200) == root << 1);
    CHECK(S_MidiPitchStep(22050, 48000, -1200) == root >> 1);
    CHECK(S_MidiPitchStep(22050, 48000, 2400) == root << 2);
    /* a fifth up is 2^(7/12) of the root to the Q24 table's precision */
    CHECK(fabs((double)S_MidiPitchStep(22050, 48000, 700) / (double)root - pow(2.0, 7.0 / 12.0)) < 1e-6);
    /* the defect measured: a 44100 Hz header rate reads exactly twice the samples a frame of the 22050 Hz synth */
    CHECK(fabs((double)S_MidiPitchStep(44100, 48000, 0) / (double)root - 2.0) < 1e-9);
}

/**
 * Loads a sample whose WAV header names a rate the bank refuses.
 *
 * @param user Unused.
 * @param id The sample id.
 * @param pcm Receives the samples.
 * @param frames Receives the count.
 * @param rate Receives 3999.
 * @return The status of bank_load.
 */
static int bank_load_low_rate(void *user, uint32_t id, int16_t **pcm, size_t *frames, uint32_t *rate)
{
    const int rc = bank_load(user, id, pcm, frames, rate);
    *rate = 3999;
    return rc;
}

/**
 * Checks that the bank loader reads a good file once per sample and refuses every bad one.
 */
static void bank_checks(void)
{
    uint8_t file[TEST_BANK_FILE_BYTES];
    bank_file(file);
    int loads = 0;
    S_MidiBank *bank = nullptr;
    CHECK(S_MidiBankLoad(file, sizeof file, bank_load, &loads, &bank) == MOTECH_OK && bank != nullptr);
    CHECK(loads == 3);
    S_MidiBankFree(bank);

    bank = nullptr;
    uint8_t bad[TEST_BANK_FILE_BYTES];
    memcpy(bad, file, sizeof bad);
    bad[0] = 'X';
    CHECK(S_MidiBankLoad(bad, sizeof bad, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT && bank == nullptr);
    CHECK(S_MidiBankLoad(file, sizeof file - 1, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT);
    memcpy(bad, file, sizeof bad);
    bank_put32(bad + TEST_BANK_HEAD_BYTES + 36, (uint32_t)TEST_BANK_SAMPLE_FRAMES + 1);
    CHECK(S_MidiBankLoad(bad, sizeof bad, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT);
    memcpy(bad, file, sizeof bad);
    bank_put32(bad + TEST_BANK_HEAD_BYTES, 5);
    CHECK(S_MidiBankLoad(bad, sizeof bad, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT);
    memcpy(bad, file, sizeof bad);
    bank_put32(bad + TEST_BANK_HEAD_BYTES + 4, 10);
    CHECK(S_MidiBankLoad(bad, sizeof bad, bank_load, nullptr, &bank) == MOTECH_ERR_NOT_FOUND && bank == nullptr);
    /* a version 1 bank, whose header carried the cartridge bank's unused sampleRate, is refused: import again */
    memcpy(bad, file, sizeof bad);
    bank_put32(bad + 4, 1);
    CHECK(S_MidiBankLoad(bad, sizeof bad, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT && bank == nullptr);
    CHECK(S_MidiBankLoad(file, sizeof file, bank_load_low_rate, nullptr, &bank) == MOTECH_ERR_FORMAT && bank == nullptr);
    CHECK(S_MidiBankLoad(nullptr, 4, bank_load, nullptr, &bank) == MOTECH_ERR_INVALID);
}

/**
 * Runs the MIDI checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    wav_checks();
    pitch_checks();
    bank_checks();

    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    CHECK(S_MidiEventCount(song) == 3);
    CHECK(S_MidiLengthTicks(song) == 192);

    S_MidiSong *bad = nullptr;
    CHECK(S_MidiParse(SONG, 10, &bad) == MOTECH_ERR_FORMAT);
    uint8_t broken[sizeof SONG];
    memcpy(broken, SONG, sizeof SONG);
    broken[0] = 'X';
    CHECK(S_MidiParse(broken, sizeof broken, &bad) == MOTECH_ERR_FORMAT);
    CHECK(S_MidiParse(SONG, sizeof SONG - 4, &bad) == MOTECH_ERR_FORMAT);
    CHECK(S_MidiParse(nullptr, 4, &bad) == MOTECH_ERR_INVALID);
    CHECK(bad == nullptr);

    S_MidiPlayer *player = S_MidiPlayerCreate(48000);
    CHECK(player != nullptr);
    CHECK(S_MidiPlayerCreate(100) == nullptr);
    CHECK(!S_MidiPlayerActive(player));

    /* a song with no instrument bank is refused, there is no synthesized stand in */
    CHECK(!S_MidiSongHasBank(song));
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_ERR_CONTRACT);
    CHECK(!S_MidiPlayerActive(player));

    S_MidiBank *bank = bank_make();
    S_MidiSongSetBank(song, bank);
    CHECK(S_MidiSongHasBank(song));
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    CHECK(S_MidiPlayerActive(player));

    static int32_t first[2 * BLOCK];
    static int32_t second[2 * BLOCK];
    S_MidiRender(player, first, BLOCK, 4096);
    CHECK(energy(first, 2 * BLOCK) > 0);
    CHECK(first[200] == first[201]);

    S_MidiPlayer *twin = S_MidiPlayerCreate(48000);
    CHECK(S_MidiPlayerStart(twin, song, false) == MOTECH_OK);
    S_MidiRender(twin, second, BLOCK, 4096);
    CHECK(memcmp(first, second, sizeof first) == 0);

    static int32_t quiet[2 * 480];
    CHECK(S_MidiPlayerStart(twin, song, false) == MOTECH_OK);
    S_MidiRender(twin, quiet, 480, 0);
    CHECK(energy(quiet, 2 * 480) == 0);

    run_blocks(player, 40);
    CHECK(!S_MidiPlayerActive(player));

    CHECK(S_MidiPlayerStart(player, song, true) == MOTECH_OK);
    run_blocks(player, 40);
    CHECK(S_MidiPlayerActive(player));
    S_MidiPlayerStop(player);
    CHECK(!S_MidiPlayerActive(player));

    /* the root key plays the sample at its own pitch at the 22050 Hz synth rate: a 689.0625 Hz sine, 137.8 sign changes in
     * 0.1 second, and a sine's shape */
    int changes = 0;
    double ratio = 0.0;
    measure(song, &changes, &ratio);
    CHECK(changes >= 135 && changes <= 141);
    CHECK(ratio > 0.45 && ratio < 0.55);

    /* an octave above the root key doubles the pitch and keeps the sine, a sawtooth or square would not */
    uint8_t octave[sizeof SONG];
    memcpy(octave, SONG, sizeof SONG);
    octave[SONG_NOTE_ON] = 72;
    octave[SONG_NOTE_OFF] = 72;
    S_MidiSong *high = nullptr;
    CHECK(S_MidiParse(octave, sizeof octave, &high) == MOTECH_OK);
    S_MidiSongSetBank(high, bank);
    measure(high, &changes, &ratio);
    CHECK(changes >= 272 && changes <= 279);
    CHECK(ratio > 0.45 && ratio < 0.55);
    S_MidiFree(high);

    /* a key outside every keymap of the instrument plays nothing */
    memcpy(octave, SONG, sizeof SONG);
    octave[SONG_NOTE_ON] = 100;
    octave[SONG_NOTE_OFF] = 100;
    CHECK(S_MidiParse(octave, sizeof octave, &high) == MOTECH_OK);
    S_MidiSongSetBank(high, bank);
    CHECK(!sounds_after(high, 1));
    S_MidiFree(high);

    /* a program change selects the instrument whose sample cycles twice as fast */
    S_MidiSong *program = nullptr;
    CHECK(S_MidiParse(PROGRAM_SONG, sizeof PROGRAM_SONG, &program) == MOTECH_OK);
    S_MidiSongSetBank(program, bank);
    measure(program, &changes, &ratio);
    CHECK(changes >= 272 && changes <= 279);
    CHECK(ratio > 0.45 && ratio < 0.55);
    S_MidiFree(program);

    /* the percussion channel plays its sample and the sample ends by itself while the note is still held */
    S_MidiSong *drum = nullptr;
    CHECK(S_MidiParse(DRUM_SONG, sizeof DRUM_SONG, &drum) == MOTECH_OK);
    S_MidiSongSetBank(drum, bank);
    CHECK(sounds_after(drum, 0));
    CHECK(!sounds_after(drum, 2));
    S_MidiPlayer *drummer = S_MidiPlayerCreate(48000);
    CHECK(S_MidiPlayerStart(drummer, drum, false) == MOTECH_OK);
    static int32_t hit[2 * BLOCK];
    S_MidiRender(drummer, hit, BLOCK, 4096);
    CHECK(energy(hit, 2 * BLOCK) > 0);
    S_MidiPlayerDestroy(drummer);
    S_MidiFree(drum);

    /* a sound with no attack time still ramps in over two milliseconds: 20 frames in, the note is far below its peak */
    uint8_t snap[TEST_BANK_FILE_BYTES];
    bank_file(snap);
    bank_put32(snap + TEST_BANK_HEAD_BYTES + 16, 0);
    S_MidiBank *snap_bank = nullptr;
    CHECK(S_MidiBankLoad(snap, sizeof snap, bank_load, nullptr, &snap_bank) == MOTECH_OK);
    S_MidiSong *snap_song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &snap_song) == MOTECH_OK);
    S_MidiSongSetBank(snap_song, snap_bank);
    S_MidiPlayer *snapper = S_MidiPlayerCreate(48000);
    CHECK(S_MidiPlayerStart(snapper, snap_song, false) == MOTECH_OK);
    static int32_t onset[2 * BLOCK];
    S_MidiRender(snapper, onset, BLOCK, 4096);
    int32_t onset_peak = 0;
    for (size_t i = 0; i < BLOCK; i++)
        if (abs(onset[2 * i]) > onset_peak)
            onset_peak = abs(onset[2 * i]);
    CHECK(onset_peak > 0);
    CHECK(abs(onset[2 * 20]) * 4 < onset_peak);
    S_MidiPlayerDestroy(snapper);
    S_MidiFree(snap_song);
    S_MidiBankFree(snap_bank);

    S_MidiPlayerDestroy(twin);
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
    S_MidiBankFree(bank);
    return 0;
}
