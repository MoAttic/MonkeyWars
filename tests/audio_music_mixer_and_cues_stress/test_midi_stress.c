/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Stress test of the MIDI parser, the sample bank, the WAV reader and the sequencer:
 * truncated and corrupt payloads, loop marks, note floods and player churn.
 */
#include <float.h>
#include <math.h>
#include <string.h>

#include "audio/tests/test_mixer.h"
#include "audio/s_midi.h"
#include "audio/s_mixer.h"
#include "check.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "test_bank.h"

constexpr uint32_t RATE = 8000;

/* A MIDI file under construction. */
typedef struct Smf {
    uint8_t bytes[16384];
    size_t size;
    size_t track; /* where the open track's length stands */
} Smf;

/**
 * Appends bytes.
 *
 * @param f The file.
 * @param data The bytes.
 * @param count Their number.
 */
static void put(Smf *f, const void *data, size_t count) {
    CHECK(count <= sizeof f->bytes - f->size);
    memcpy(f->bytes + f->size, data, count);
    f->size += count;
}

/**
 * Appends a delta time.
 *
 * @param f The file.
 * @param value The ticks, under 2 to the 28.
 */
static void put_delta(Smf *f, uint32_t value) {
    uint8_t out[4];
    size_t n = 0;
    for (int shift = 21; shift >= 0; shift -= 7)
        if (shift == 0 || (value >> (uint32_t)shift))
            out[n++] = (uint8_t)(((value >> (uint32_t)shift) & 0x7fu) | (shift ? 0x80u : 0u));
    put(f, out, n);
}

/**
 * Appends one channel message.
 *
 * @param f The file.
 * @param delta The ticks before it.
 * @param status The status byte.
 * @param a The first data byte.
 * @param b The second data byte.
 */
static void put_message(Smf *f, uint32_t delta, uint8_t status, uint8_t a, uint8_t b) {
    put_delta(f, delta);
    const uint8_t m[3] = {status, a, b};
    put(f, m, (status & 0xf0u) == 0xc0 || (status & 0xf0u) == 0xd0 ? 2 : 3);
}

/**
 * Appends one of the importer's loop marks.
 *
 * @param f The file.
 * @param delta The ticks before it.
 * @param count The repeats, 0 for a mark that never repeats, 255 for one without end.
 * @param target The tick to go back to.
 * @param index Which event at that tick.
 */
static void put_loop(Smf *f, uint32_t delta, uint8_t count, uint32_t target, uint8_t index) {
    put_delta(f, delta);
    const uint8_t m[15] = {0xff,
                           0x7f,
                           12,
                           'M',
                           'W',
                           'S',
                           'Q',
                           0x2d,
                           1,
                           count,
                           (uint8_t)(target >> 24u),
                           (uint8_t)(target >> 16u),
                           (uint8_t)(target >> 8u),
                           (uint8_t)target,
                           index};
    put(f, m, sizeof m);
}

/**
 * Starts a file of one track.
 *
 * @param f The file.
 * @param division Ticks per quarter note.
 */
static void begin(Smf *f, uint16_t division) {
    const uint8_t head[22] = {
        'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, (uint8_t)(division >> 8u), (uint8_t)division,
        'M', 'T', 'r', 'k', 0, 0, 0, 0};
    f->size = 0;
    put(f, head, sizeof head);
    f->track = 18;
}

/**
 * Ends the track and writes its length.
 *
 * @param f The file.
 * @param delta The ticks before the end mark.
 */
static void finish(Smf *f, uint32_t delta) {
    static const uint8_t end[3] = {0xff, 0x2f, 0};
    put_delta(f, delta);
    put(f, end, sizeof end);
    const uint32_t length = (uint32_t)(f->size - f->track - 4);
    for (size_t i = 0; i < 4; i++)
        f->bytes[f->track + i] = (uint8_t)(length >> (8u * (3 - (uint32_t)i)));
}

/**
 * Parses bytes held in a buffer of their exact size, so a read past the end is caught by the
 * sanitizer.
 *
 * @param bytes The bytes.
 * @param size Their number.
 * @param song Receives the song.
 * @return The status of the parse.
 */
static int parse_exact(const uint8_t *bytes, size_t size, S_MidiSong **song) {
    uint8_t *copy = malloc(size ? size : 1);
    CHECK(copy != nullptr);
    if (size)
        memcpy(copy, bytes, size);
    const int rc = S_MidiParse(copy, size, song);
    free(copy);
    return rc;
}

/**
 * Renders frames of a player and checks that the sound stays finite.
 *
 * @param p The player.
 * @param frames The frame count.
 * @return The largest magnitude of the direct mix.
 */
static float render(S_MidiPlayer *p, size_t frames) {
    float top = 0.0f;
    while (frames) {
        float mix[2 * 128] = {0};
        float send[128] = {0};
        const size_t n = frames < 128 ? frames : 128;
        S_MidiRender(p, mix, send, n, 1.0f);
        for (size_t i = 0; i < 2 * n; i++) {
            CHECK(isfinite(mix[i]));
            top = fabsf(mix[i]) > top ? fabsf(mix[i]) : top;
        }
        for (size_t i = 0; i < n; i++)
            CHECK(isfinite(send[i]));
        frames -= n;
    }
    return top;
}

/**
 * Writes a song that uses every message the player acts on.
 *
 * @param f The file.
 */
static void rich_song(Smf *f) {
    static const uint8_t tempo[7] = {0, 0xff, 0x51, 3, 0x07, 0xa1, 0x20};
    static const uint8_t sysex[5] = {0, 0xf0, 2, 1, 0xf7};
    begin(f, 96);
    put(f, tempo, sizeof tempo);
    put(f, sysex, sizeof sysex);
    put_message(f, 0, 0xc0, 1, 0);
    put_message(f, 0, 0xb0, 7, 100);
    put_message(f, 0, 0xb0, 10, 0);
    put_message(f, 0, 0xb0, 11, 127);
    put_message(f, 0, 0xb0, 91, 127);
    put_message(f, 0, 0x90, 60, 127);
    put_message(f, 1, 0x99, 40, 127);
    put_message(f, 1, 0xa0, 60, 5);
    put_message(f, 1, 0xd0, 64, 0);
    put_message(f, 1, 0xe0, 127, 127);
    put_message(f, 1, 0xe0, 0, 0);
    put_message(f, 1, 0x80, 60, 0);
    put_message(f, 1, 0x90, 127, 1);
    put_message(f, 1, 0xb0, 123, 0);
    put_message(f, 1, 0xb0, 120, 0);
    finish(f, 96);
}

/**
 * Checks that every prefix of a file is refused and leaves no song, and that corrupt bytes are
 * refused or played.
 *
 * @param bank The bank.
 */
static void check_truncated_and_corrupt(const S_MidiBank *bank) {
    static Smf f;
    rich_song(&f);
    S_MidiSong *song = nullptr;
    CHECK(parse_exact(f.bytes, f.size, &song) == MOTECH_OK);
    S_MidiFree(song);
    for (size_t size = 0; size < f.size; size++) {
        song = (S_MidiSong *)&f;
        CHECK(parse_exact(f.bytes, size, &song) == MOTECH_ERR_FORMAT);
        CHECK(song == nullptr);
    }
    S_MidiPlayer *p = S_MidiPlayerCreate(RATE);
    CHECK(p != nullptr);
    /* one byte of the track at a time takes every extreme: the division is left alone, so a tick
     * stays cheap */
    static const uint8_t values[] = {0x00, 0x01, 0x2f, 0x51, 0x7f, 0x80, 0x90, 0xf0, 0xff};
    size_t taken = 0;
    for (size_t at = 22; at < f.size; at++) {
        for (size_t v = 0; v < sizeof values; v++) {
            const uint8_t kept = f.bytes[at];
            f.bytes[at] = values[v];
            song = nullptr;
            const int rc = parse_exact(f.bytes, f.size, &song);
            CHECK(rc == MOTECH_OK ? song != nullptr : rc == MOTECH_ERR_FORMAT && song == nullptr);
            if (rc == MOTECH_OK) {
                taken++;
                S_MidiSongSetBank(song, bank);
                CHECK(S_MidiPlayerStart(p, song, true) == MOTECH_OK);
                (void)render(p, 16);
                S_MidiPlayerStop(p);
                S_MidiFree(song);
            }
            f.bytes[at] = kept;
        }
    }
    CHECK(taken > 0);
    S_MidiPlayerDestroy(p);
}

/**
 * Checks the header, chunk and event forms the parser refuses.
 */
static void check_refused_forms(void) {
    static Smf f;
    static Smf bad;
    begin(&f, 96);
    put_message(&f, 0, 0x90, 60, 100);
    finish(&f, 10);
    static const struct {
        size_t at;
        uint8_t value;
    } head[] = {{0, 'X'}, {4, 0xff},  {7, 5},  {7, 0xff},  {9, 2},     {8, 0xff}, {11, 0},
                {11, 65}, {10, 0xff}, {13, 0}, {12, 0x80}, {18, 0xff}, {21, 0xff}};
    S_MidiSong *song = nullptr;
    for (size_t i = 0; i < sizeof head / sizeof head[0]; i++) {
        bad = f;
        bad.bytes[head[i].at] = head[i].value;
        CHECK(parse_exact(bad.bytes, bad.size, &song) == MOTECH_ERR_FORMAT && !song);
    }
    static const struct {
        uint8_t bytes[8];
        size_t size;
    } events[] = {
        {{0, 60, 100}, 3},                      /* data with no running status */
        {{0x80, 0x80, 0x80, 0x80, 0}, 5},       /* a delta of five bytes */
        {{0xff, 0xff, 0xff, 0x7f}, 4},          /* a delta and nothing after it */
        {{0, 0xf1, 0}, 3},                      /* a system common status */
        {{0, 0xfe}, 2},                         /* active sensing */
        {{0, 0x90, 0x80, 1}, 4},                /* a data byte with its top bit */
        {{0, 0x90, 60, 0x80}, 4},               /* the second one too */
        {{0, 0xff, 0x51, 2, 1, 1}, 6},          /* a short tempo */
        {{0, 0xff, 0x51, 3, 0, 0, 0}, 7},       /* a tempo of 0 */
        {{0, 0xff, 0x01, 0x7f}, 4},             /* a meta event past the track */
        {{0, 0xf0, 0xff, 0xff, 0xff, 0x7f}, 6}, /* a huge system exclusive */
        {{0, 0xff, 0x7f, 5, 'M', 'W', 'S', 'Q'}, 8},
    };
    for (size_t i = 0; i < sizeof events / sizeof events[0]; i++) {
        begin(&bad, 96);
        put(&bad, events[i].bytes, events[i].size);
        finish(&bad, 10);
        CHECK(parse_exact(bad.bytes, bad.size, &song) == MOTECH_ERR_FORMAT && !song);
    }
    begin(&bad, 96); /* a song of no length */
    finish(&bad, 0);
    CHECK(parse_exact(bad.bytes, bad.size, &song) == MOTECH_ERR_FORMAT && !song);
    begin(&bad, 96); /* the delta times pass 32 bits */
    for (int i = 0; i < 17; i++)
        put_message(&bad, 0x0fffffffu, 0x90, 60, 100);
    finish(&bad, 0);
    CHECK(parse_exact(bad.bytes, bad.size, &song) == MOTECH_ERR_FORMAT && !song);
    CHECK(S_MidiParse(nullptr, 100, &song) == MOTECH_ERR_INVALID);
    CHECK(S_MidiParse(f.bytes, f.size, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_MidiEventCount(nullptr) == 0 && S_MidiLengthTicks(nullptr) == 0);
    CHECK(!S_MidiSongHasBank(nullptr));
    S_MidiSongSetBank(nullptr, nullptr);
    S_MidiFree(nullptr);
}

/**
 * Parses a song, plays it once and tells the frames until the player falls silent.
 *
 * @param f The file.
 * @param bank The bank.
 * @param limit The most frames to render.
 * @return The frames rendered in blocks of 128, limit when it never ends.
 */
static size_t play_out(const Smf *f, const S_MidiBank *bank, size_t limit) {
    S_MidiSong *song = nullptr;
    CHECK(parse_exact(f->bytes, f->size, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    S_MidiPlayer *p = S_MidiPlayerCreate(RATE);
    CHECK(p && S_MidiPlayerStart(p, song, false) == MOTECH_OK);
    size_t frames = 0;
    while (S_MidiPlayerActive(p) && frames < limit) {
        (void)render(p, 128);
        frames += 128;
    }
    S_MidiPlayerDestroy(p);
    S_MidiFree(song);
    return frames < limit ? frames : limit;
}

/**
 * Checks the loop marks: refused targets, counted loops that end, nested ones, the loop counter
 * limit and a loop without end. A tick is 500 microseconds here, 4 frames.
 *
 * @param bank The bank.
 */
static void check_loops(const S_MidiBank *bank) {
    static Smf f;
    S_MidiSong *song = nullptr;
    static const struct {
        uint8_t count;
        uint32_t target;
        uint8_t index;
    } refused[] = {{1, 11, 0}, {1, UINT32_MAX, 0}, {1, 0, 1}, {1, 0, 255}, {1, 5, 0}, {255, 10, 0}};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        begin(&f, 1000);
        put_message(&f, 0, 0x90, 60, 100);
        put_loop(&f, 10, refused[i].count, refused[i].target, refused[i].index);
        finish(&f, 10);
        CHECK(parse_exact(f.bytes, f.size, &song) == MOTECH_ERR_FORMAT && !song);
    }

    begin(&f, 1000);
    put_message(&f, 0, 0x90, 60, 100);
    put_loop(&f, 100, 4, 0, 0);
    finish(&f, 0);
    size_t frames = play_out(&f, bank, 100000);
    const size_t passes = 5; /* 400 frames each */
    CHECK(frames >= passes * 400 && frames < passes * 400 + 1000);

    /* two counted loops to the same event nest: the inner one runs again on every turn of the outer
     * one */
    begin(&f, 1000);
    put_message(&f, 0, 0xc0, 0, 0);
    put_loop(&f, 1, 254, 0, 0);
    put_loop(&f, 0, 254, 0, 0);
    finish(&f, 1);
    frames = play_out(&f, bank, 1000000);
    const size_t turns = 255; /* of each loop, one tick of 4 frames a turn of the inner one */
    CHECK(frames >= turns * turns * 4 && frames < 1000000);

    /* 256 counted loops fit and one more does not */
    for (size_t loops = 256; loops <= 257; loops++) {
        begin(&f, 1000);
        for (size_t i = 0; i < loops; i++) {
            put_message(&f, 1, 0xc0, 0, 0);
            put_loop(&f, 0, 1, (uint32_t)i + 1, 0);
        }
        finish(&f, 1);
        CHECK(parse_exact(f.bytes, f.size, &song) ==
              (loops == 256 ? MOTECH_OK : MOTECH_ERR_FORMAT));
        S_MidiFree(song);
    }

    /* a loop without end of one tick keeps playing and still returns from every render */
    begin(&f, 1000);
    put_message(&f, 0, 0x90, 60, 100);
    put_loop(&f, 1, 255, 0, 0);
    finish(&f, 0);
    CHECK(play_out(&f, bank, 40000) == 40000);
}

/**
 * Checks a flood of notes past the voice count, unended notes and the player's churn.
 *
 * @param bank The bank.
 */
static void check_flood_and_churn(const S_MidiBank *bank) {
    static Smf f;
    begin(&f, 1000);
    for (int i = 0; i < 1024; i++)
        put_message(&f, 0, (uint8_t)(0x90 + i % 16), (uint8_t)(i % 128), (uint8_t)(1 + i % 127));
    for (int i = 0; i < 256; i++)
        put_message(&f, 1, (uint8_t)(0x90 + i % 16), 60, 127);
    finish(&f, 100);
    S_MidiSong *song = nullptr;
    CHECK(parse_exact(f.bytes, f.size, &song) == MOTECH_OK);
    CHECK(S_MidiEventCount(song) == 1280 && S_MidiLengthTicks(song) == 356);

    S_MidiPlayer *p = S_MidiPlayerCreate(RATE);
    CHECK(p != nullptr);
    CHECK(S_MidiPlayerStart(p, song, false) == MOTECH_ERR_CONTRACT);
    S_MidiSongSetBank(song, bank);
    CHECK(S_MidiPlayerStart(nullptr, song, false) == MOTECH_ERR_INVALID);
    CHECK(S_MidiPlayerStart(p, nullptr, false) == MOTECH_ERR_INVALID);
    for (int i = 0; i < 200; i++) {
        CHECK(S_MidiPlayerStart(p, song, i % 2) == MOTECH_OK);
        CHECK(S_MidiPlayerActive(p));
        (void)render(p, (size_t)(i % 7));
        if (i % 3 == 0) {
            S_MidiPlayerStop(p);
            CHECK(!S_MidiPlayerActive(p) && render(p, 128) == 0.0f);
        }
    }
    CHECK(S_MidiPlayerStart(p, song, false) == MOTECH_OK);
    CHECK(render(p, 2000) > 0.0f);
    (void)render(p, 4000);
    CHECK(!S_MidiPlayerActive(p));
    CHECK(S_MidiPlayerStart(p, song, false) == MOTECH_OK);
    float mix[2] = {0};
    float send[1] = {0};
    S_MidiRender(nullptr, mix, send, 1, 1.0f);
    S_MidiRender(p, nullptr, send, 1, 1.0f);
    S_MidiRender(p, mix, nullptr, 1, 1.0f);
    S_MidiRender(p, nullptr, nullptr, 0, 1.0f);
    CHECK(mix[0] == 0.0f && send[0] == 0.0f);
    S_MidiPlayerStop(nullptr);
    CHECK(!S_MidiPlayerActive(nullptr));
    S_MidiPlayerDestroy(p);
    S_MidiPlayerDestroy(nullptr);
    S_MidiFree(song);
}

/**
 * Makes a song of one long note with the bank bound.
 *
 * @param bank The bank.
 * @return The song, never null.
 */
static S_MidiSong *held_song(const S_MidiBank *bank) {
    static Smf f;
    begin(&f, 96);
    put_message(&f, 0, 0x90, 60, 127);
    finish(&f, 100000);
    S_MidiSong *song = nullptr;
    CHECK(parse_exact(f.bytes, f.size, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    return song;
}

/**
 * Churns songs through the mixer with fades of every length, and destroys it with songs still
 * waiting.
 *
 * @param bank The bank.
 */
static void check_mixer_music_churn(const S_MidiBank *bank) {
    static const uint32_t fades[] = {0, 1, 37, 984, UINT32_MAX};
    static const float gains[] = {0.0f, 1.0f, -FLT_MAX, FLT_MAX, FLT_TRUE_MIN};
    const MoTechCvar full = {.value = 1.0f};
    S_Mixer *m = test_mixer(RATE, &full, &full);
    CHECK(m != nullptr);
    int16_t out[2 * 384];
    S_MidiSong *song = held_song(nullptr);
    CHECK(S_MixerMusicPlay(m, song, 1.0f, false, 0) == MOTECH_ERR_CONTRACT);
    CHECK(S_MixerMusicPlay(m, song, NAN, false, 0) == MOTECH_ERR_INVALID);
    S_MidiFree(song); /* a refused song stays with its caller */
    for (size_t i = 0; i < 400; i++) {
        song = held_song(bank);
        CHECK(S_MixerMusicPlay(m, song, gains[i % 5], i % 2, fades[i / 3 % 5]) == MOTECH_OK);
        if (i % 3 == 0)
            CHECK(S_MixerMusicFade(m, (float)(i % 2), fades[i % 5]) == MOTECH_OK);
        if (i % 7 == 0)
            CHECK(S_MixerMusicStop(m) == MOTECH_OK);
        CHECK(S_MixerMix(m, out, i % 4 * 128) == (int)(i % 4 * 128));
    }
    CHECK(S_MixerMusicStop(m) == MOTECH_OK);
    CHECK(S_MixerMix(m, out, 384) == 384);
    CHECK(!S_MixerMusicActive(m));
    /* one song playing, one waiting for its fade and a few still in the ring */
    for (int i = 0; i < 8; i++) {
        CHECK(S_MixerMusicPlay(m, held_song(bank), 1.0f, true, 1000) == MOTECH_OK);
        if (i < 2)
            CHECK(S_MixerMix(m, out, 128) == 128);
    }
    S_MixerDestroy(m);
}

/**
 * Checks the pitch step at the ends of the cents range.
 */
static void check_pitch_step(void) {
    static const int32_t cents[] = {-19200, -1200, -101, -100, -99,  -1,       0,
                                    1,      99,    100,  1199, 9600, INT32_MAX};
    CHECK(S_MidiPitchStep(22050, 22050, INT32_MIN) < S_MidiPitchStep(22050, 22050, -1200));
    CHECK(S_MidiPitchStep(22050, 22050, -1000000) < S_MidiPitchStep(22050, 22050, -1200));
    uint64_t last = 0;
    for (size_t i = 0; i < sizeof cents / sizeof cents[0]; i++) {
        const uint64_t step = S_MidiPitchStep(22050, 22050, cents[i]);
        CHECK(step >= last);
        last = step;
        CHECK(S_MidiPitchStep(96000, 8000, cents[i]) < (uint64_t)1 << 48u);
    }
    CHECK(S_MidiPitchStep(22050, 22050, 0) == (uint64_t)1 << 32u);
    CHECK(S_MidiPitchStep(22050, 22050, 1200) == (uint64_t)1 << 33u);
    CHECK(S_MidiPitchStep(3999, 8000, 0) == 0 && S_MidiPitchStep(96001, 8000, 0) == 0);
    CHECK(S_MidiPitchStep(UINT32_MAX, 8000, 0) == 0 && S_MidiPitchStep(22050, UINT32_MAX, 0) == 0);
}

/**
 * Writes a 16 bit mono WAV of three samples.
 *
 * @param out 50 writable bytes.
 * @param rate The sample rate.
 */
static void small_wav(uint8_t *out, uint32_t rate) {
    static const uint8_t base[50] = {'R', 'I', 'F', 'F', 42, 0, 0, 0, 'W', 'A', 'V', 'E', 'f',
                                     'm', 't', ' ', 16,  0,  0, 0, 1, 0,   1,   0,   0,   0,
                                     0,   0,   0,   0,   0,  0, 2, 0, 16,  0,   'd', 'a', 't',
                                     'a', 6,   0,   0,   0,  1, 0, 2, 0,   3,   0};
    memcpy(out, base, sizeof base);
    bank_put32(out + 24, rate);
}

/**
 * Checks the WAV reader against truncated, corrupt and odd files.
 */
static void check_wav(void) {
    uint8_t wav[50];
    int16_t *pcm = nullptr;
    size_t frames = 0;
    uint32_t rate = 0;
    small_wav(wav, 4000);
    CHECK(S_MidiWavDecode(wav, sizeof wav, &pcm, &frames, &rate) == MOTECH_OK);
    CHECK(frames == 3 && rate == 4000 && pcm[2] == 3);
    free(pcm);
    for (size_t size = 0; size < sizeof wav; size++) {
        uint8_t *copy = malloc(size ? size : 1);
        CHECK(copy != nullptr);
        if (size)
            memcpy(copy, wav, size);
        CHECK(S_MidiWavDecode(copy, size, &pcm, &frames, &rate) == MOTECH_ERR_FORMAT);
        CHECK(pcm == nullptr && frames == 0 && rate == 0);
        free(copy);
    }
    static const uint32_t rates[] = {0, 1, 37, 984, 3999, 96001, UINT32_MAX};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        small_wav(wav, rates[i]);
        CHECK(S_MidiWavDecode(wav, sizeof wav, &pcm, &frames, &rate) == MOTECH_ERR_FORMAT);
    }
    static const struct {
        size_t at;
        uint32_t value;
    } bad[] = {{16, 15}, {16, UINT32_MAX}, {16, 0}, {40, 0}, {40, 1},
               {40, 7},  {40, UINT32_MAX}, {20, 3}, {34, 8}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        small_wav(wav, 22050);
        bank_put32(wav + bad[i].at, bad[i].value);
        CHECK(S_MidiWavDecode(wav, sizeof wav, &pcm, &frames, &rate) == MOTECH_ERR_FORMAT && !pcm);
    }
    small_wav(wav, 96000);
    bank_put32(wav + 40, 5); /* an odd byte at the end is dropped */
    CHECK(S_MidiWavDecode(wav, sizeof wav, &pcm, &frames, &rate) == MOTECH_OK && frames == 2);
    free(pcm);
    CHECK(S_MidiWavDecode(nullptr, 50, &pcm, &frames, &rate) == MOTECH_ERR_INVALID);
    CHECK(S_MidiWavDecode(wav, 50, nullptr, &frames, &rate) == MOTECH_ERR_INVALID);
    CHECK(S_MidiWavDecode(wav, 50, &pcm, nullptr, &rate) == MOTECH_ERR_INVALID);
    CHECK(S_MidiWavDecode(wav, 50, &pcm, &frames, nullptr) == MOTECH_ERR_INVALID);
}

/* What the hostile loader hands back. */
typedef struct Hostile {
    int status;
    size_t frames;
    uint32_t rate;
    bool no_pcm;
} Hostile;

/**
 * Loads a sample as the case says.
 *
 * @param user The case.
 * @param id Unused.
 * @param pcm Receives the samples.
 * @param frames Receives the count.
 * @param rate Receives the rate.
 * @return The status of the case.
 */
static int hostile_load(void *user, uint32_t id, int16_t **pcm, size_t *frames, uint32_t *rate) {
    const Hostile *h = user;
    (void)id;
    if (h->status != MOTECH_OK)
        return h->status;
    *pcm = h->no_pcm ? nullptr : calloc(4, sizeof **pcm);
    *frames = h->frames;
    *rate = h->rate;
    return MOTECH_OK;
}

/**
 * Checks that a truncated or corrupt bank and a failing sample load leave nothing loaded.
 */
static void check_bank(void) {
    uint8_t file[TEST_BANK_FILE_BYTES];
    bank_file(file);
    S_MidiBank *bank = nullptr;
    for (size_t size = 0; size < sizeof file; size++) {
        CHECK(S_MidiBankLoad(file, size, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT);
        CHECK(bank == nullptr);
    }
    static const struct {
        size_t at;
        uint8_t value;
    } bad[] = {{0, 'X'},       {4, 2},         {8, 0},         {12, 0},        {12, 2},
               {14, 0xff},     {16 + 2, 1},    {16 + 8, 128},  {16 + 10, 127}, {16 + 12, 128},
               {16 + 14, 128}, {16 + 15, 255}, {16 + 28, 128}, {16 + 29, 128}, {16 + 44, 128},
               {16 + 45, 128}, {16 + 39, 1}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        bank_file(file);
        file[bad[i].at] = bad[i].value;
        CHECK(S_MidiBankLoad(file, sizeof file, bank_load, nullptr, &bank) == MOTECH_ERR_FORMAT &&
              !bank);
    }
    bank_file(file);
    const Hostile cases[] = {
        {MOTECH_ERR_NOMEM, 4, 22050, false},
        {MOTECH_OK, 0, 22050, false},
        {MOTECH_OK, SIZE_MAX, 22050, false},
        {MOTECH_OK, 4, 0, false},
        {MOTECH_OK, 4, 984, false},
        {MOTECH_OK, 4, UINT32_MAX, false},
        {MOTECH_OK, 4, 22050, true},
        {MOTECH_OK, 4, 22050, false}, /* the loops end past four frames */
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        Hostile h = cases[i];
        const int want = h.status != MOTECH_OK ? h.status : MOTECH_ERR_FORMAT;
        CHECK(S_MidiBankLoad(file, sizeof file, hostile_load, &h, &bank) == want && !bank);
    }
    CHECK(S_MidiBankLoad(nullptr, sizeof file, bank_load, nullptr, &bank) == MOTECH_ERR_INVALID);
    CHECK(S_MidiBankLoad(file, sizeof file, nullptr, nullptr, &bank) == MOTECH_ERR_INVALID);
    CHECK(S_MidiBankLoad(file, sizeof file, bank_load, nullptr, nullptr) == MOTECH_ERR_INVALID);
    S_MidiBankFree(nullptr);
}

/**
 * Runs the MIDI stress checks.
 *
 * @return 0 when every check passes.
 */
int main(void) {
    S_MidiBank *bank = bank_make();
    check_truncated_and_corrupt(bank);
    check_refused_forms();
    check_loops(bank);
    check_flood_and_churn(bank);
    check_mixer_music_churn(bank);
    check_pitch_step();
    check_wav();
    check_bank();
    S_MidiBankFree(bank);
    return 0;
}
