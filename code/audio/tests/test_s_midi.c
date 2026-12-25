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

constexpr size_t BLOCK = 4800;      /* 0.1 second at 48000 Hz */
constexpr uint32_t SLOW_RATE = 8000; /* the lowest output rate, for checks of song time that no rate changes */
constexpr size_t SLOW_BLOCK = 800;  /* 0.1 second at SLOW_RATE */

static size_t s_frames = BLOCK; /* the frames of one rendered block, 0.1 second of the player's rate */

/**
 * Sums the absolute sample values of a block.
 *
 * @param acc The block.
 * @param count The sample count.
 * @return The sum.
 */
static double energy(const float *acc, size_t count)
{
    double sum = 0.0;
    for (size_t i = 0; i < count; i++)
        sum += fabs((double)acc[i]);
    return sum;
}

static float s_send[BLOCK]; /* the effect send of the last render */

/**
 * Renders one block of the direct mix, and the effect send into s_send.
 *
 * @param player The player.
 * @param block Receives 2 * s_frames samples.
 */
static void render(S_MidiPlayer *player, float *block)
{
    memset(block, 0, 2 * s_frames * sizeof *block);
    memset(s_send, 0, sizeof s_send);
    S_MidiRender(player, block, s_send, s_frames, 1.0f);
}

/**
 * Renders seconds of audio into a scratch block and drops it.
 *
 * @param player The player.
 * @param blocks The number of 0.1 second blocks.
 */
static void run_blocks(S_MidiPlayer *player, int blocks)
{
    static float sink[2 * BLOCK];
    for (int i = 0; i < blocks; i++)
        render(player, sink);
}

/**
 * Finds the largest sample of one channel of a block.
 *
 * @param block The block.
 * @param channel 0 for left, 1 for right.
 * @return The peak.
 */
static double block_peak(const float *block, size_t channel)
{
    double top = 0.0;
    for (size_t i = 0; i < BLOCK; i++)
        top = fmax(top, fabs((double)block[2 * i + channel]));
    return top;
}

/**
 * Builds a song of one track from its events, plays it on the test bank and renders one block after a number of blocks.
 *
 * @param events The track bytes, the end of track mark included.
 * @param size Their count.
 * @param skip The 0.01 second steps to play first.
 * @param block Receives the block.
 */
static void play_events(const uint8_t *events, size_t size, int skip, float *block)
{
    uint8_t file[512] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k'};
    CHECK(size < 256);
    file[21] = (uint8_t)size;
    memcpy(file + 22, events, size);
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(file, 22 + size, &song) == MOTECH_OK);
    S_MidiBank *bank = bank_make();
    S_MidiSongSetBank(song, bank);
    S_MidiPlayer *player = S_MidiPlayerCreate(48000);
    CHECK(player != nullptr);
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    s_frames = BLOCK / 10; /* a skipped step only has to get past the 2 ms attack */
    run_blocks(player, skip);
    s_frames = BLOCK;
    render(player, block);
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
    S_MidiBankFree(bank);
}

#define PLAY(skip, block, ...) \
    play_events((const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), skip, block)
/* A note of the test bank's sine held for ten seconds at 192 ticks a second. */
#define HELD_NOTE(status, velocity) 0x00, (status), 60, (velocity), 0x8f, 0x00, 0x80 + (status) % 16, 60, 0
#define TRACK_END 0x00, 0xff, 0x2f, 0x00

/**
 * Checks that every volume control is squared, that pan and expression are heard and that the effect send is split off, as
 * the cartridge's sequence player mixes a note. The old player took volume and velocity linearly and ignored the rest.
 */
static void control_checks(void)
{
    static float full[2 * BLOCK], half[2 * BLOCK], side[2 * BLOCK], wet[2 * BLOCK];
    PLAY(1, full, HELD_NOTE(0x90, 127), TRACK_END);
    const double loud = block_peak(full, 0);
    /* a full scale note at the centre: 20000 times 0.707 times the player's own 31506 of 32768, squared */
    CHECK(fabs(loud - 20000.0 * cos(64.0 / 127.0 * 1.5707963) * pow(31506.0 / 32768.0, 2.0)) < 60.0);
    CHECK(energy(s_send, BLOCK) == 0.0);

    PLAY(1, half, HELD_NOTE(0x90, 64), TRACK_END);
    CHECK(fabs(block_peak(half, 0) / loud - pow(64.0 / 127.0, 2.0)) < 0.005);
    PLAY(1, half, 0x00, 0xb0, 7, 64, HELD_NOTE(0x90, 127), TRACK_END);
    CHECK(fabs(block_peak(half, 0) / loud - pow(64.0 / 127.0, 2.0)) < 0.005);
    PLAY(1, half, 0x00, 0xb0, 11, 64, HELD_NOTE(0x90, 127), TRACK_END);
    CHECK(fabs(block_peak(half, 0) / loud - pow(64.0 / 127.0, 2.0)) < 0.005);

    PLAY(1, side, 0x00, 0xb0, 10, 0, HELD_NOTE(0x90, 127), TRACK_END);
    CHECK(block_peak(side, 1) == 0.0 && fabs(block_peak(side, 0) / loud - 1.0 / cos(64.0 / 127.0 * 1.5707963)) < 0.01);
    PLAY(1, side, 0x00, 0xb0, 10, 127, HELD_NOTE(0x90, 127), TRACK_END);
    CHECK(block_peak(side, 0) == 0.0 && block_peak(side, 1) > loud);

    PLAY(1, wet, 0x00, 0xb0, 91, 127, HELD_NOTE(0x90, 127), TRACK_END);
    CHECK(energy(wet, 2 * BLOCK) == 0.0 && energy(s_send, BLOCK) > 0.0);

    /* a full bend up of 200 cents raises the 689 Hz root by 2^(2/12) */
    static float bent[2 * BLOCK];
    PLAY(1, bent, 0x00, 0xe0, 127, 127, HELD_NOTE(0x90, 127), TRACK_END);
    int changes = 0;
    for (size_t i = 1; i < BLOCK; i++)
        changes += (bent[2 * (i - 1)] < 0.0f) != (bent[2 * i] < 0.0f);
    CHECK(changes >= 152 && changes <= 157);
}

/**
 * Checks that a channel 10 track is heard on a bank without a percussion set: it plays its own program. The old player
 * looked for the missing set and the cartridge's instrument on that channel was silent in every song.
 */
static void percussion_checks(void)
{
    uint8_t file[TEST_BANK_FILE_BYTES];
    bank_file(file);
    bank_put32(file + 12, 2); /* drop the percussion record */
    S_MidiBank *bank = nullptr;
    CHECK(S_MidiBankLoad(file, sizeof file - TEST_BANK_RECORD_BYTES, bank_load, nullptr, &bank) == MOTECH_OK);
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(DRUM_SONG, sizeof DRUM_SONG, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    S_MidiPlayer *player = S_MidiPlayerCreate(SLOW_RATE);
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    static float block[2 * SLOW_BLOCK];
    s_frames = SLOW_BLOCK;
    run_blocks(player, 2);
    render(player, block);
    CHECK(energy(block, 2 * SLOW_BLOCK) > 0.0);
    s_frames = BLOCK;
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
    S_MidiBankFree(bank);
}

/**
 * Checks the loop marks the importer writes: a track repeats on its own while the longest track still runs. The old player
 * skipped the marks, so a short riff sounded once and then fell silent.
 */
static void loop_checks(void)
{
    /* two tracks at 192 ticks a second: a note of 24 ticks every 96 ticks that loops without end, and a silent long one.
     * The loop goes back to tick 0 past one event, the program change, so to the note itself. */
    uint8_t file[] = {
        'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, 0, 2, 0, 96, 'M', 'T', 'r', 'k', 0, 0, 0, 31,
        0x00, 0xc0, 0, 0x00, 0x90, 60, 100, 0x18, 0x80, 60, 0,
        0x48, 0xff, 0x7f, 12, 'M', 'W', 'S', 'Q', 0x2d, 255, 255, 0, 0, 0, 0, 1, 0x00, 0xff, 0x2f, 0x00,
        'M', 'T', 'r', 'k', 0, 0, 0, 5, 0xa0, 0x00, 0xff, 0x2f, 0x00};
    constexpr size_t LOOP_COUNT = 42;
    constexpr size_t LOOP_SKIP = 48;
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(file, sizeof file, &song) == MOTECH_OK);
    CHECK(S_MidiEventCount(song) == 3);
    S_MidiBank *bank = bank_make();
    S_MidiSongSetBank(song, bank);
    S_MidiPlayer *player = S_MidiPlayerCreate(SLOW_RATE);
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    static float block[2 * SLOW_BLOCK];
    s_frames = SLOW_BLOCK;
    /* 0.5 second a repeat: the first tenth of each holds the note and the fourth is silent, for ten seconds and more */
    for (int repeat = 0; repeat < 25; repeat++) {
        render(player, block);
        CHECK(energy(block, 2 * SLOW_BLOCK) > 0.0);
        run_blocks(player, 2);
        render(player, block);
        CHECK(energy(block, 2 * SLOW_BLOCK) == 0.0);
        run_blocks(player, 1);
    }
    CHECK(S_MidiPlayerActive(player));
    S_MidiFree(song);

    /* a loop counted twice plays its body three times and then ends */
    file[LOOP_COUNT] = 0;
    file[LOOP_COUNT + 1] = 2;
    CHECK(S_MidiParse(file, sizeof file, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    for (int repeat = 0; repeat < 4; repeat++) {
        render(player, block);
        CHECK((energy(block, 2 * SLOW_BLOCK) > 0.0) == (repeat < 3));
        run_blocks(player, 4);
    }
    s_frames = BLOCK;
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);

    /* a loop to an event that is not there is refused */
    file[LOOP_SKIP] = 9;
    CHECK(S_MidiParse(file, sizeof file, &song) == MOTECH_ERR_FORMAT);
    S_MidiBankFree(bank);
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
    static float block[2 * BLOCK];
    render(player, block);
    int changes = 0;
    double squares = 0.0;
    double peak = 0.0;
    for (size_t i = 1; i < BLOCK; i++) {
        const float a = block[2 * (i - 1)];
        const float b = block[2 * i];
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
    static float block[2 * SLOW_BLOCK];
    S_MidiPlayer *player = S_MidiPlayerCreate(SLOW_RATE);
    CHECK(player != nullptr);
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    s_frames = SLOW_BLOCK;
    run_blocks(player, skip);
    render(player, block);
    s_frames = BLOCK;
    S_MidiPlayerDestroy(player);
    return energy(block, 2 * SLOW_BLOCK) > 0;
}

/**
 * Checks the refusals that keep the audio thread bounded: a gain that is not finite renders nothing, a tempo under a
 * microsecond a tick is refused, and counted loops over no time, nested four deep, do not multiply their repeats.
 */
static void bound_checks(void)
{
    uint8_t tempo[sizeof SONG];
    memcpy(tempo, SONG, sizeof SONG);
    tempo[26] = 0;
    tempo[27] = 0;
    tempo[28] = 95; /* the division is 96 */
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(tempo, sizeof tempo, &song) == MOTECH_ERR_FORMAT);
    tempo[28] = 96;
    CHECK(S_MidiParse(tempo, sizeof tempo, &song) == MOTECH_OK);
    S_MidiFree(song);

#define ZERO_LOOP 0x00, 0xff, 0x7f, 12, 'M', 'W', 'S', 'Q', 0x2d, 0, 254, 0, 0, 0, 0, 0
    static const uint8_t nested[] = {
        'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k', 0, 0, 0, 76,
        0x00, 0x90, 60, 100, ZERO_LOOP, ZERO_LOOP, ZERO_LOOP, ZERO_LOOP, 0x60, 0x80, 60, 0, 0x00, 0xff, 0x2f, 0x00};
#undef ZERO_LOOP
    CHECK(S_MidiParse(nested, sizeof nested, &song) == MOTECH_OK);
    CHECK(S_MidiEventCount(song) == 5);
    S_MidiBank *bank = bank_make();
    S_MidiSongSetBank(song, bank);
    S_MidiPlayer *player = S_MidiPlayerCreate(SLOW_RATE);
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);

    static float mix[2 * SLOW_BLOCK];
    S_MidiRender(player, mix, s_send, SLOW_BLOCK, NAN);
    S_MidiRender(player, mix, s_send, SLOW_BLOCK, INFINITY);
    CHECK(energy(mix, 2 * SLOW_BLOCK) == 0.0);
    S_MidiRender(player, mix, s_send, SLOW_BLOCK, 1.0f);
    CHECK(energy(mix, 2 * SLOW_BLOCK) > 0.0);

    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
    S_MidiBankFree(bank);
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
        wav[44 + 2 * i + 1] = (uint8_t)((uint16_t)want[i] / 256);
    }
    static const uint8_t tag[4] = {'a', 'd', 'p', 'c'};
    memcpy(wav + 52, tag, sizeof tag);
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
    CHECK(root == ((uint64_t)22050 << 32u) / 48000);
    CHECK(fabs((double)root / 4294967296.0 - 22050.0 / 48000.0) < 1e-9);
    CHECK(S_MidiPitchStep(22050, 48000, 1200) == root << 1u);
    CHECK(S_MidiPitchStep(22050, 48000, -1200) == root >> 1u);
    CHECK(S_MidiPitchStep(22050, 48000, 2400) == root << 2u);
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
    /* a version 2 bank, whose records lack the instrument's volume, pan and bend range, is refused: import again */
    memcpy(bad, file, sizeof bad);
    bank_put32(bad + 4, 2);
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
    control_checks();
    percussion_checks();
    loop_checks();
    bound_checks();

    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    CHECK(S_MidiEventCount(song) == 2); /* the tempo and the note, whose off is its length */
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

    static float first[2 * BLOCK];
    static float second[2 * BLOCK];
    render(player, first);
    CHECK(energy(first, 2 * BLOCK) > 0);
    CHECK(fabs((double)first[200] / (double)first[201] - 1.0) < 0.02); /* pan 64 of 127 is a hair right of the centre */

    S_MidiPlayer *twin = S_MidiPlayerCreate(48000);
    CHECK(S_MidiPlayerStart(twin, song, false) == MOTECH_OK);
    render(twin, second);
    for (size_t i = 0; i < sizeof first / sizeof first[0]; i++)
        CHECK(first[i] == second[i]);

    static float quiet[2 * 480];
    CHECK(S_MidiPlayerStart(twin, song, false) == MOTECH_OK);
    S_MidiRender(twin, quiet, s_send, 480, 0.0f);
    CHECK(energy(quiet, sizeof quiet / sizeof quiet[0]) == 0);

    /* four seconds of a one second song */
    S_MidiPlayer *slow = S_MidiPlayerCreate(SLOW_RATE);
    CHECK(S_MidiPlayerStart(slow, song, false) == MOTECH_OK);
    s_frames = SLOW_BLOCK;
    run_blocks(slow, 40);
    CHECK(!S_MidiPlayerActive(slow));

    CHECK(S_MidiPlayerStart(slow, song, true) == MOTECH_OK);
    run_blocks(slow, 40);
    CHECK(S_MidiPlayerActive(slow));
    S_MidiPlayerStop(slow);
    CHECK(!S_MidiPlayerActive(slow));
    s_frames = BLOCK;
    S_MidiPlayerDestroy(slow);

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
    static float hit[2 * BLOCK];
    render(drummer, hit);
    CHECK(energy(hit, 2 * BLOCK) > 0);
    S_MidiPlayerDestroy(drummer);
    S_MidiFree(drum);

    /* a sound with no attack time stands at its full level on its first frame, so a drum keeps its hit */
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
    static float onset[2 * BLOCK];
    render(snapper, onset);
    const double onset_peak = block_peak(onset, 0);
    CHECK(onset_peak > 0.0);
    /* the sine is a quarter turn in after 8 of its samples, 17.4 frames: its first crest is already as high as any */
    CHECK(fabs((double)onset[(size_t)2 * 17]) > 0.98 * onset_peak);
    S_MidiPlayerDestroy(snapper);
    S_MidiFree(snap_song);
    S_MidiBankFree(snap_bank);

    S_MidiPlayerDestroy(twin);
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
    S_MidiBankFree(bank);
    return 0;
}
