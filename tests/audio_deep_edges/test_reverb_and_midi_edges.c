/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Hostile input tests of the effect bus, the WAV decoder, the bank loader, the MIDI parser and the player, and
 * pulls cut at 37 Hz and 984 Hz that give the same samples as one pull.
 */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "audio/tests/test_mixer.h"
#include "audio/s_midi.h"
#include "audio/s_mixer.h"
#include "audio/s_reverb.h"
#include "audio/tests/check.h"
#include "audio/tests/test_bank.h"
#include "motech/status.h"

/* Format 0, division 96: tempo 500000, C4 on at tick 0, off at tick 96, end of track at tick 192. */
static const uint8_t SONG[] = {
    'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
    'M', 'T', 'r', 'k', 0, 0, 0, 19,
    0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20,
    0x00, 0x90, 60, 100,
    0x60, 0x80, 60, 0,
    0x60, 0xff, 0x2f, 0x00,
};

constexpr size_t FRAMES = 12000; /* half a second at 24000 Hz */
constexpr uint32_t RATE = 24000;
constexpr size_t PULL = 64;                 /* frames of the short renders */
constexpr size_t PULL_SAMPLES = 2 * PULL;   /* their stereo samples */

/**
 * Parses a copy of the bytes held in a block of their exact size, so a read past the end is caught.
 *
 * @param bytes The file bytes.
 * @param size The byte count, above 0.
 * @param song Receives the song.
 * @return The status of S_MidiParse.
 */
static int parse_exact(const uint8_t *bytes, size_t size, S_MidiSong **song)
{
    uint8_t *copy = malloc(size);
    CHECK(copy != nullptr);
    memcpy(copy, bytes, size);
    const int rc = S_MidiParse(copy, size, song);
    free(copy);
    return rc;
}

/**
 * Wraps track bytes in a format 0 file and parses it.
 *
 * @param events The track bytes.
 * @param size Their count.
 * @param song Receives the song.
 * @return The status of S_MidiParse.
 */
static int parse_events(const uint8_t *events, size_t size, S_MidiSong **song)
{
    static const uint8_t head[] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k'};
    static uint8_t file[8192];
    CHECK(size <= sizeof file - sizeof head - 4);
    memcpy(file, head, sizeof head);
    file[18] = 0;
    file[19] = 0;
    file[20] = (uint8_t)(size >> 8u);
    file[21] = (uint8_t)size;
    memcpy(file + 22, events, size);
    return parse_exact(file, 22 + size, song);
}

#define REFUSED(...)                                                                                            \
    do {                                                                                                        \
        S_MidiSong *none_ = nullptr;                                                                            \
        static const uint8_t bytes_[] = {__VA_ARGS__};                                                          \
        CHECK(parse_events(bytes_, sizeof bytes_, &none_) == MOTECH_ERR_FORMAT && none_ == nullptr);            \
    } while (0)

/**
 * Checks the rates the bus takes and that two buses answer alike.
 */
static void reverb_rates(void)
{
    static const uint32_t bad[] = {0, 1, 7999, 192001, UINT32_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(S_ReverbCreate(bad[i]) == nullptr);
    S_ReverbDestroy(nullptr);
    /* the first echo leaves section 0 after its input delay of 160 samples at 22050 Hz, scaled to the rate */
    static const uint32_t rates[] = {8000, 22050, 192000};
    static const size_t onset[] = {58, 160, 1393};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        S_Reverb *r = S_ReverbCreate(rates[i]);
        CHECK(r != nullptr);
        CHECK(S_ReverbSample(r, 16000.0f) == 0.0f);
        for (size_t n = 1; n < onset[i]; n++)
            CHECK(S_ReverbSample(r, 0.0f) == 0.0f);
        CHECK(S_ReverbSample(r, 0.0f) < 0.0f);
        S_ReverbDestroy(r);
    }
}

/**
 * Checks that the bus stays finite under huge input, ignores subnormal input and falls to exact silence.
 */
static void reverb_levels(void)
{
    S_Reverb *r = S_ReverbCreate(8000);
    CHECK(r != nullptr);
    for (size_t n = 0; n < 8000; n++)
        CHECK(S_ReverbSample(r, n % 2 ? FLT_TRUE_MIN : -FLT_MIN / 2.0f) == 0.0f);
    for (size_t n = 0; n < 8000; n++)
        CHECK(isfinite(S_ReverbSample(r, n % 2 ? 1e30f : -1e30f)));
    S_ReverbDestroy(r);

    r = S_ReverbCreate(8000);
    CHECK(r != nullptr);
    (void)S_ReverbSample(r, 32767.0f);
    for (size_t n = 0; n < 200000; n++)
        CHECK(isfinite(S_ReverbSample(r, 0.0f)));
    for (size_t n = 0; n < 4000; n++)
        CHECK(S_ReverbSample(r, 0.0f) == 0.0f);
    S_ReverbDestroy(r);

    /* input that is not a number is outside the contract of the bus: it must only stay inside its memory */
    r = S_ReverbCreate(8000);
    CHECK(r != nullptr);
    for (size_t n = 0; n < 4000; n++)
        (void)S_ReverbSample(r, n % 3 == 0 ? NAN : (n % 3 == 1 ? INFINITY : -INFINITY));
    S_ReverbDestroy(r);
    r = S_ReverbCreate(8000);
    CHECK(r != nullptr && S_ReverbSample(r, 0.0f) == 0.0f);
    S_ReverbDestroy(r);
}

/**
 * Checks the quarter circle split at its ends and past them.
 */
static void reverb_split(void)
{
    float dry = -1.0f;
    float wet = -1.0f;
    S_ReverbSplit(0, &dry, &wet);
    CHECK(dry == 1.0f && wet == 0.0f);
    static const unsigned full[] = {127, 128, 255, INT_MAX, UINT_MAX};
    for (size_t i = 0; i < sizeof full / sizeof full[0]; i++) {
        S_ReverbSplit(full[i], &dry, &wet);
        CHECK(dry == 0.0f && wet == 1.0f);
    }
    float last = -1.0f;
    for (unsigned effect = 0; effect <= 127; effect++) {
        S_ReverbSplit(effect, &dry, &wet);
        CHECK(wet > last && dry >= 0.0f && fabsf(dry * dry + wet * wet - 1.0f) < 1e-5f);
        last = wet;
    }
}

/**
 * Checks the WAV decoder over truncated files, bad tags, oversized chunks and the ends of the rate range.
 */
static void wav_edges(void)
{
    static const uint8_t wav[] = {'R', 'I', 'F', 'F', 0,    0,    0,    0,    'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
                                  16,  0,   0,   0,   1,    0,    1,    0,    0x22, 0x56, 0,  0,   0x44, 0xac, 0,  0,
                                  2,   0,   16,  0,   'd',  'a',  't',  'a',  4,   0,   0,   0,   1,   0,   2,   0};
    int16_t *pcm = nullptr;
    size_t frames = 0;
    uint32_t rate = 0;
    for (size_t size = 0; size < sizeof wav; size++) {
        uint8_t *cut = malloc(size ? size : 1);
        CHECK(cut != nullptr);
        memcpy(cut, wav, size);
        CHECK(S_MidiWavDecode(cut, size, &pcm, &frames, &rate) == MOTECH_ERR_FORMAT);
        CHECK(pcm == nullptr && frames == 0 && rate == 0);
        free(cut);
    }
    uint8_t bad[sizeof wav];
    static const size_t tags[] = {0, 8, 12, 36};
    for (size_t i = 0; i < sizeof tags / sizeof tags[0]; i++) {
        memcpy(bad, wav, sizeof wav);
        bad[tags[i]] = 'x';
        CHECK(S_MidiWavDecode(bad, sizeof bad, &pcm, &frames, &rate) == MOTECH_ERR_FORMAT);
    }
    static const size_t lengths[] = {16, 40};
    for (size_t i = 0; i < sizeof lengths / sizeof lengths[0]; i++) {
        memcpy(bad, wav, sizeof wav);
        bank_put32(bad + lengths[i], UINT32_MAX);
        CHECK(S_MidiWavDecode(bad, sizeof bad, &pcm, &frames, &rate) == MOTECH_ERR_FORMAT);
    }
    static const uint32_t rates[] = {0, 3999, 4000, 96000, 96001, UINT32_MAX};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        memcpy(bad, wav, sizeof wav);
        bank_put32(bad + 24, rates[i]);
        const int rc = S_MidiWavDecode(bad, sizeof bad, &pcm, &frames, &rate);
        if (rates[i] == 4000 || rates[i] == 96000) {
            CHECK(rc == MOTECH_OK && frames == 2 && rate == rates[i]);
            free(pcm);
        } else {
            CHECK(rc == MOTECH_ERR_FORMAT && pcm == nullptr);
        }
    }
}

/**
 * Checks the pitch step and the bank loader at their limits.
 */
static void bank_edges(void)
{
    CHECK(S_MidiPitchStep(3999, 48000, 0) == 0 && S_MidiPitchStep(96001, 48000, 0) == 0);
    CHECK(S_MidiPitchStep(22050, 7999, 0) == 0 && S_MidiPitchStep(22050, 192001, 0) == 0);
    CHECK(S_MidiPitchStep(0, 0, 0) == 0);
    CHECK(S_MidiPitchStep(96000, 8000, INT32_MAX) >= S_MidiPitchStep(96000, 8000, 9600));
    CHECK(S_MidiPitchStep(4000, 192000, INT32_MIN) <= S_MidiPitchStep(4000, 192000, -18000));

    uint8_t file[TEST_BANK_FILE_BYTES];
    bank_file(file);
    S_MidiBank *bank = nullptr;
    for (size_t size = 0; size < sizeof file; size++)
        CHECK(S_MidiBankLoad(file, size, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT && bank == nullptr);
    static const uint32_t counts[] = {0, 2, 4, 65537, UINT32_MAX};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        bank_file(file);
        bank_put32(file + 12, counts[i]);
        CHECK(S_MidiBankLoad(file, sizeof file, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT && bank == nullptr);
    }
    /* an empty loop and a loop that runs backward */
    static const uint32_t starts[] = {TEST_BANK_SAMPLE_FRAMES, UINT32_MAX};
    for (size_t i = 0; i < sizeof starts / sizeof starts[0]; i++) {
        bank_file(file);
        bank_put32(file + TEST_BANK_HEAD_BYTES + 32, starts[i]);
        CHECK(S_MidiBankLoad(file, sizeof file, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT && bank == nullptr);
    }
    bank_file(file);
    CHECK(S_MidiBankLoad(file, sizeof file, nullptr, nullptr, &bank) == MOTECH_ERR_INVALID);
    CHECK(S_MidiBankLoad(file, sizeof file, bank_load, nullptr, nullptr) == MOTECH_ERR_INVALID);
    S_MidiBankFree(nullptr);
}

/**
 * Checks that every truncation of a song is refused and that a song with one damaged byte either is refused or plays.
 *
 * @param bank The test bank.
 */
static void midi_damage(const S_MidiBank *bank)
{
    S_MidiSong *song = nullptr;
    for (size_t size = 1; size < sizeof SONG; size++)
        CHECK(parse_exact(SONG, size, &song) == MOTECH_ERR_FORMAT && song == nullptr);
    CHECK(S_MidiParse(SONG, 0, &song) == MOTECH_ERR_FORMAT);
    CHECK(S_MidiParse(SONG, sizeof SONG, nullptr) == MOTECH_ERR_INVALID);

    S_MidiPlayer *player = S_MidiPlayerCreate(RATE);
    CHECK(player != nullptr);
    static const uint8_t values[] = {0x00, 0x01, 0x7f, 0x80, 0xff};
    for (size_t at = 0; at < sizeof SONG; at++) {
        for (size_t v = 0; v < sizeof values; v++) {
            uint8_t hurt[sizeof SONG];
            memcpy(hurt, SONG, sizeof SONG);
            hurt[at] = values[v];
            const int rc = parse_exact(hurt, sizeof hurt, &song);
            if (rc != MOTECH_OK) {
                CHECK(rc == MOTECH_ERR_FORMAT && song == nullptr);
                continue;
            }
            S_MidiSongSetBank(song, bank);
            CHECK(S_MidiPlayerStart(player, song, true) == MOTECH_OK);
            float mix[PULL_SAMPLES] = {0.0f};
            float send[PULL] = {0.0f};
            S_MidiRender(player, mix, send, PULL, 1.0f);
            for (size_t i = 0; i < PULL_SAMPLES; i++)
                CHECK(isfinite(mix[i]));
            S_MidiPlayerStop(player);
            S_MidiFree(song);
        }
    }
    S_MidiPlayerDestroy(player);
}

/**
 * Checks the refusals of headers, events and loop marks.
 */
static void midi_refusals(void)
{
    static const struct {
        size_t at;
        uint8_t value;
    } head[] = {{0, 'X'}, {4, 0xff}, {7, 5}, {9, 2}, {10, 1}, {11, 0}, {11, 2}, {13, 0}, {12, 0xe7}, {14, 'X'}, {18, 0xff}};
    S_MidiSong *song = nullptr;
    for (size_t i = 0; i < sizeof head / sizeof head[0]; i++) {
        uint8_t bad[sizeof SONG];
        memcpy(bad, SONG, sizeof SONG);
        bad[head[i].at] = head[i].value;
        CHECK(parse_exact(bad, sizeof bad, &song) == MOTECH_ERR_FORMAT && song == nullptr);
    }
    REFUSED(0x00, 0xff, 0x2f, 0x00);                                     /* a song of no length */
    REFUSED(0x60, 0x90, 60, 100);                                        /* no end of track */
    REFUSED(0x81, 0x80, 0x80, 0x80, 0x00, 0xff, 0x2f, 0x00);             /* a delta of five bytes */
    REFUSED(0x60, 0xff, 0x51, 0x03, 0, 0, 0, 0x00, 0xff, 0x2f, 0x00);    /* a tempo of zero */
    REFUSED(0x60, 0xff, 0x51, 0x02, 0, 1, 0x00, 0xff, 0x2f, 0x00);       /* a short tempo */
    REFUSED(0x60, 0xff, 0x01, 0x7f, 'a', 0x00, 0xff, 0x2f, 0x00);        /* a meta length past the track */
    REFUSED(0x60, 0xf0, 0xff, 0xff, 0xff, 0x7f, 0x00, 0xff, 0x2f, 0x00); /* a huge system exclusive */
    REFUSED(0x60, 0xf1, 0x00, 0x00, 0xff, 0x2f, 0x00);                   /* a system common status */
    REFUSED(0x60, 60, 100, 0x00, 0xff, 0x2f, 0x00);                      /* running status with none */
    REFUSED(0x60, 0x90, 0x80, 100, 0x00, 0xff, 0x2f, 0x00);              /* a key with the high bit */
    REFUSED(0x60, 0x90, 60, 0x80, 0x00, 0xff, 0x2f, 0x00);               /* a velocity with the high bit */
    /* loop marks: a short one, one past every event, and one without end that goes to its own tick */
    REFUSED(0x60, 0xff, 0x7f, 5, 'M', 'W', 'S', 'Q', 0x2d, 0x00, 0xff, 0x2f, 0x00);
    REFUSED(0x60, 0xff, 0x7f, 12, 'M', 'W', 'S', 'Q', 0x2d, 0, 2, 0xff, 0xff, 0xff, 0xff, 0, 0x00, 0xff, 0x2f, 0x00);
    REFUSED(0x60, 0xc0, 0, 0x00, 0xff, 0x7f, 12, 'M', 'W', 'S', 'Q', 0x2d, 0, 0, 0, 0, 0, 0x60, 0, 0x00, 0xff, 0x2f,
            0x00);
}

/**
 * Writes a track of one program change followed by counted loops that each go back to it.
 *
 * @param out Room for 3 + 16 * loops + 4 bytes.
 * @param loops The loop count.
 * @return The byte count.
 */
static size_t loop_track(uint8_t *out, size_t loops)
{
    static const uint8_t mark[16] = {0x01, 0xff, 0x7f, 12, 'M', 'W', 'S', 'Q', 0x2d, 0, 2, 0, 0, 0, 0, 0};
    static const uint8_t first[3] = {0x00, 0xc0, 0};
    static const uint8_t end[4] = {0x00, 0xff, 0x2f, 0x00};
    memcpy(out, first, sizeof first);
    size_t at = sizeof first;
    for (size_t i = 0; i < loops; i++, at += sizeof mark)
        memcpy(out + at, mark, sizeof mark);
    memcpy(out + at, end, sizeof end);
    return at + sizeof end;
}

/**
 * Checks the limits on counted loops and on tracks. The oversized songs are only parsed.
 */
static void midi_limits(void)
{
    static uint8_t track[3 + 16 * 257 + 4];
    S_MidiSong *song = nullptr;
    CHECK(parse_events(track, loop_track(track, 256), &song) == MOTECH_OK);
    CHECK(S_MidiEventCount(song) == 257);
    S_MidiFree(song);
    CHECK(parse_events(track, loop_track(track, 257), &song) == MOTECH_ERR_FORMAT && song == nullptr);

    static uint8_t many[14 + 65 * 12] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, 0, 64, 0, 96};
    static const uint8_t chunk[12] = {'M', 'T', 'r', 'k', 0, 0, 0, 4, 0x01, 0xff, 0x2f, 0x00};
    for (size_t i = 0; i < 65; i++)
        memcpy(many + 14 + i * sizeof chunk, chunk, sizeof chunk);
    CHECK(S_MidiParse(many, sizeof many - sizeof chunk, &song) == MOTECH_OK && S_MidiLengthTicks(song) == 1);
    S_MidiFree(song);
    many[11] = 65;
    CHECK(S_MidiParse(many, sizeof many, &song) == MOTECH_ERR_FORMAT && song == nullptr);
    CHECK(S_MidiEventCount(nullptr) == 0 && S_MidiLengthTicks(nullptr) == 0);
    S_MidiFree(nullptr);
}

/**
 * Checks the player against null arguments, hostile counts and gains, and repeated starts and stops.
 *
 * @param song A song with its bank.
 */
static void player_edges(const S_MidiSong *song)
{
    static const uint32_t bad[] = {0, 7999, 192001, UINT32_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(S_MidiPlayerCreate(bad[i]) == nullptr);
    S_MidiPlayer *player = S_MidiPlayerCreate(RATE);
    CHECK(player != nullptr);
    CHECK(S_MidiPlayerStart(nullptr, song, false) == MOTECH_ERR_INVALID);
    CHECK(S_MidiPlayerStart(player, nullptr, false) == MOTECH_ERR_INVALID);
    CHECK(!S_MidiPlayerActive(nullptr));
    S_MidiPlayerStop(nullptr);
    S_MidiPlayerDestroy(nullptr);
    S_MidiSongSetBank(nullptr, nullptr);
    CHECK(!S_MidiSongHasBank(nullptr));

    float mix[PULL_SAMPLES];
    float send[PULL];
    for (size_t i = 0; i < PULL_SAMPLES; i++)
        mix[i] = 5.0f;
    for (size_t i = 0; i < PULL; i++)
        send[i] = 5.0f;
    /* an idle player touches nothing, whatever count it is given */
    S_MidiRender(player, mix, send, SIZE_MAX, 1.0f);
    for (int round = 0; round < 100; round++) {
        CHECK(S_MidiPlayerStart(player, song, round % 2 == 0) == MOTECH_OK);
        CHECK(S_MidiPlayerActive(player));
        S_MidiPlayerStop(player);
        S_MidiPlayerStop(player);
        CHECK(!S_MidiPlayerActive(player));
    }
    CHECK(S_MidiPlayerStart(player, song, true) == MOTECH_OK);
    S_MidiRender(player, mix, send, 0, 1.0f);
    S_MidiRender(nullptr, mix, send, PULL, 1.0f);
    S_MidiRender(player, nullptr, send, PULL, 1.0f);
    S_MidiRender(player, mix, nullptr, PULL, 1.0f);
    S_MidiRender(player, mix, send, PULL, 0.0f);
    for (size_t i = 0; i < PULL_SAMPLES; i++)
        CHECK(mix[i] == 5.0f);
    for (size_t i = 0; i < PULL; i++)
        CHECK(send[i] == 5.0f);

    static const float gains[] = {-1.0f, 1e20f, FLT_TRUE_MIN};
    for (size_t g = 0; g < sizeof gains / sizeof gains[0]; g++) {
        memset(mix, 0, sizeof mix);
        S_MidiRender(player, mix, send, PULL, gains[g]);
        for (size_t i = 0; i < PULL_SAMPLES; i++)
            CHECK(isfinite(mix[i]));
    }
    /* a gain that is not finite is outside the contract of the player and leaves it able to restart clean */
    S_MidiRender(player, mix, send, PULL, NAN);
    S_MidiRender(player, mix, send, PULL, INFINITY);
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    memset(mix, 0, sizeof mix);
    S_MidiRender(player, mix, send, PULL, 1.0f);
    for (size_t i = 0; i < PULL_SAMPLES; i++)
        CHECK(isfinite(mix[i]));
    S_MidiPlayerDestroy(player);
}

/**
 * Renders FRAMES frames of a looping song in pulls of a cadence.
 *
 * @param song The song with its bank.
 * @param hz Pulls a second, 0 for one pull of everything.
 * @param mix Receives 2 * FRAMES samples.
 * @param send Receives FRAMES samples.
 */
static void player_pulls(const S_MidiSong *song, size_t hz, float *mix, float *send)
{
    S_MidiPlayer *player = S_MidiPlayerCreate(RATE);
    CHECK(player != nullptr && S_MidiPlayerStart(player, song, true) == MOTECH_OK);
    memset(mix, 0, 2 * FRAMES * sizeof *mix);
    memset(send, 0, FRAMES * sizeof *send);
    size_t done = 0;
    for (size_t pull = 1; done < FRAMES; pull++) {
        size_t due = hz ? pull * RATE / hz : FRAMES;
        due = due < FRAMES ? due : FRAMES;
        S_MidiRender(player, mix + 2 * done, send + done, due - done, 1.0f);
        done = due;
    }
    S_MidiPlayerDestroy(player);
}

/**
 * Mixes FRAMES frames of a song and a looped sound effect through a new mixer in pulls of a cadence.
 *
 * @param bank The test bank.
 * @param volume The master volume.
 * @param music The music volume.
 * @param hz Pulls a second, 0 for one pull of everything.
 * @param out Receives 2 * FRAMES samples.
 */
static void mixer_pulls(const S_MidiBank *bank, const MoTechCvar *volume, const MoTechCvar *music, size_t hz,
                        int16_t *out)
{
    static int16_t tone[100];
    for (size_t i = 0; i < 100; i++)
        tone[i] = (int16_t)(i < 50 ? 9000 : -9000);
    const MoTechPcm pcm = {tone, 100, 1, 22050};
    const MoTechPlayDesc desc = {&pcm, MOTECH_AUDIO_SFX, 1.0f, 0.25f, true};
    S_Mixer *mixer = test_mixer(RATE, volume, music);
    CHECK(mixer != nullptr);
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    CHECK(S_MixerMusicPlay(mixer, song, 1.0f, true, 0) == MOTECH_OK);
    CHECK(S_MixerSetEffect(mixer, 0.5f) == MOTECH_OK);
    CHECK(S_MixerPlay(mixer, &desc) > 0);
    CHECK(S_MixerMix(mixer, nullptr, 0) == 0);
    size_t done = 0;
    for (size_t pull = 1; done < FRAMES; pull++) {
        size_t due = hz ? pull * RATE / hz : FRAMES;
        due = due < FRAMES ? due : FRAMES;
        CHECK(S_MixerMix(mixer, out + 2 * done, due - done) == (int)(due - done));
        done = due;
    }
    S_MixerDestroy(mixer);
}

/**
 * Checks that the cadence of the pulls changes no sample, and that hostile volumes and counts are held.
 *
 * @param song A song with its bank.
 * @param bank The test bank.
 */
static void cadence(const S_MidiSong *song, const S_MidiBank *bank)
{
    static const size_t rates[] = {37, 984};
    static float mix[2][2 * FRAMES];
    static float send[2][FRAMES];
    static int16_t out[2][2 * FRAMES];
    MoTechCvar volume = {.value = 1.0f};
    MoTechCvar music = {.value = 1.0f};
    player_pulls(song, 0, mix[0], send[0]);
    mixer_pulls(bank, &volume, &music, 0, out[0]);
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; r++) {
        player_pulls(song, rates[r], mix[1], send[1]);
        for (size_t n = 0; n < FRAMES; n++)
            CHECK(mix[0][2 * n] == mix[1][2 * n] && mix[0][2 * n + 1] == mix[1][2 * n + 1] && send[0][n] == send[1][n]);
        mixer_pulls(bank, &volume, &music, rates[r], out[1]);
        CHECK(memcmp(out[0], out[1], sizeof out[0]) == 0);
    }

    /* a volume that is not a number or not above 0 is silence, one past full is full */
    static const float silent[] = {NAN, -INFINITY, -1.0f, 0.0f};
    for (size_t i = 0; i < sizeof silent / sizeof silent[0]; i++) {
        volume.value = silent[i];
        mixer_pulls(bank, &volume, &music, 0, out[1]);
        for (size_t n = 0; n < 2 * FRAMES; n++)
            CHECK(out[1][n] == 0);
    }
    static const float loud[] = {INFINITY, FLT_MAX};
    for (size_t i = 0; i < sizeof loud / sizeof loud[0]; i++) {
        volume.value = loud[i];
        mixer_pulls(bank, &volume, &music, 0, out[1]);
        CHECK(memcmp(out[0], out[1], sizeof out[0]) == 0);
    }

    S_Mixer *mixer = test_mixer(RATE, &volume, &music);
    CHECK(mixer != nullptr);
    CHECK(S_MixerMix(mixer, out[1], (size_t)INT_MAX + 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(mixer, out[1], SIZE_MAX) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMix(mixer, nullptr, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetEffect(mixer, NAN) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetEffect(mixer, INFINITY) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetEffect(mixer, -FLT_TRUE_MIN) == MOTECH_ERR_INVALID);
    CHECK(S_MixerSetEffect(mixer, FLT_TRUE_MIN) == MOTECH_OK);
    CHECK(S_MixerMusicFade(mixer, NAN, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMusicFade(mixer, 1.5f, 1) == MOTECH_ERR_INVALID);
    CHECK(S_MixerMusicFade(mixer, 0.0f, UINT32_MAX) == MOTECH_OK);
    CHECK(S_MixerMix(mixer, out[1], 64) == 64);
    for (int i = 0; i < 3; i++)
        CHECK(S_MixerMusicStop(mixer) == MOTECH_OK);
    CHECK(S_MixerMix(mixer, out[1], 64) == 64);
    CHECK(!S_MixerMusicActive(mixer));
    S_MixerDestroy(mixer);
}

/**
 * Runs the effect bus and MIDI edge checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    reverb_rates();
    reverb_levels();
    reverb_split();
    wav_edges();
    bank_edges();
    S_MidiBank *bank = bank_make();
    midi_damage(bank);
    midi_refusals();
    midi_limits();
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    player_edges(song);
    cadence(song, bank);
    S_MidiFree(song);
    S_MidiBankFree(bank);
    return 0;
}
