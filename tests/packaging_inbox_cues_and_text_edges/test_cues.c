// SPDX-License-Identifier: GPL-3.0-or-later
/* The cue table of inst_cues.h against a synthetic sound bank that is then emptied, cut short and
 * damaged. */
#include <errno.h>
#include <math.h>

#include "packaging/native/inst_cues.h"
#include "packaging/native/inst_midi.h"

#include "fixtures.h"

enum {
    SLICE_AT = 0x1000,
    AUDIO_SIZE = 2048,
    CONTAINER = 32,
    SAMPLES = 512,
    BANK = 1024,
    SEQUENCE = 68 + 3,
    SOUNDS = 5,
};

typedef struct {
    uint8_t audio[AUDIO_SIZE];
    size_t size; /* the bytes the bank really uses */
    size_t keys, weights, index, record, group, song_keys, song_header;
    InstPayload payloads[2];
    InstPackSlice slice;
} Bank;

/* Writes a pack head of count sections at *cursor and returns its offset. */
static size_t pack_head(uint8_t *a, size_t *cursor, uint32_t count) {
    const size_t at = *cursor;
    put_be32(a + at, count);
    *cursor += 4 + 4 * (size_t)count;
    return at;
}

static void pack_section(uint8_t *a, size_t pack, uint32_t index, size_t at) {
    put_be32(a + pack + 4 + 4 * (size_t)index, (uint32_t)(at - pack));
}

/* A key table: a word, the count, then the words. */
static size_t key_table(uint8_t *a, size_t *cursor, const uint32_t *words, uint32_t count) {
    const size_t at = *cursor;
    put_be32(a + at + 4, count);
    for (uint32_t i = 0; i < count; ++i)
        put_be32(a + at + 8 + 4 * (size_t)i, words[i]);
    *cursor += 8 + 4 * (size_t)count;
    return at;
}

static void bank_make(Bank *b) {
    static const uint32_t ids[SOUNDS] = INST_CUES_REQUIRED_CUES;
    static const uint32_t weights[SOUNDS] = {1, 1, 1, 1, 1};
    static const uint32_t song = INST_CUES_REQUIRED_TRACK;
    memset(b, 0, sizeof *b);
    uint8_t *a = b->audio;
    put_be32(a, SLICE_AT + CONTAINER);
    put_be32(a + 4, SLICE_AT + SAMPLES);
    put_be32(a + 8, SLICE_AT + SAMPLES);
    put_be32(a + 12, SLICE_AT + BANK);
    put_be32(a + 16, SLICE_AT + BANK);

    uint8_t *c = a + CONTAINER;
    put_be32(c, 2);       /* files */
    put_be32(c + 12, 32); /* second file */
    put_be16(c + 34, 1);  /* banks */
    put_be32(c + 36, 64); /* bank record */
    put_be16(c + 64, 1);  /* instruments */
    put_be32(c + 76, 96); /* instrument */
    put_be16(c + 110, 1); /* sounds */
    put_be32(c + 112, 128);
    put_be32(c + 128, 208); /* envelope of the sound */
    put_be32(c + 216, 400000); /* its release time */
    put_be32(c + 136, 160); /* wave of the sound */
    c[141] = 127;           /* volume of the sound */
    put_be32(c + 164, 9);   /* wave length, base 0, type 0 */
    put_be32(c + 172, 192); /* loop */
    put_be32(c + 196, 16);  /* loop end */
    put_be32(c + 200, 1);   /* repeats */

    size_t at = BANK;
    const size_t bank = pack_head(a, &at, 2);
    const size_t instruments = pack_head(a, &at, 6);
    pack_section(a, bank, 0, instruments);
    b->keys = key_table(a, &at, ids, SOUNDS);
    b->weights = key_table(a, &at, weights, SOUNDS);
    b->index = pack_head(a, &at, SOUNDS);
    pack_section(a, instruments, 0, b->keys);
    pack_section(a, instruments, 1, b->weights);
    pack_section(a, instruments, 2, b->index);

    const size_t variant = pack_head(a, &at, 2);
    for (uint32_t i = 0; i < SOUNDS; ++i)
        pack_section(a, b->index, i, variant);
    pack_section(a, variant, 0, at);
    at += 4;
    b->group = at;
    pack_section(a, variant, 1, b->group);
    put_be32(a + at, INST_VOICE_RECORD_BYTES);
    put_be32(a + at + 4, 1);
    b->record = at + 8;
    put_be16(a + b->record + 8, 0xffff);
    put_be16(a + b->record + 10, 0xffff);
    at += 8 + INST_VOICE_RECORD_BYTES + 2;

    for (uint32_t i = 3; i < 6; ++i) { /* three empty preset tables */
        pack_section(a, instruments, i, at);
        at += 8;
    }

    const size_t songs = pack_head(a, &at, 2);
    pack_section(a, bank, 1, songs);
    b->song_keys = key_table(a, &at, &song, 1);
    const size_t index = pack_head(a, &at, 2);
    pack_section(a, songs, 0, b->song_keys);
    pack_section(a, songs, 1, index);
    b->song_header = at;
    pack_section(a, index, 0, at);
    pack_section(a, index, 1, at);
    put_be32(a + at, 100);
    uint8_t *seq = a + at + INST_SONG_HEADER_BYTES;
    put_be32(seq, 68);       /* the one track */
    put_be32(seq + 64, 480); /* division */
    seq[68] = 0;
    seq[69] = 0xff;
    seq[70] = 0x2f;
    at += INST_SONG_HEADER_BYTES + SEQUENCE;
    CHECK(at <= AUDIO_SIZE);
    b->size = at;

    b->payloads[0] = (InstPayload){.start = SAMPLES, .size = 9, .kind = "adpcm"};
    b->payloads[1] = (InstPayload){
        .start = b->song_header, .size = INST_SONG_HEADER_BYTES + SEQUENCE, .kind = "sequence"};
    b->slice = (InstPackSlice){.name = "audio", .offset = SLICE_AT, .size = at};
}

/* Decodes and builds the bank text from a copy of exactly the slice's size, so a sanitizer sees
 * every overread. */
static int decode(const Bank *b, size_t size, size_t payloads, InstCueList *cues,
                  InstCueList *tracks) {
    uint8_t *copy = malloc(size ? size : 1);
    CHECK(copy != nullptr);
    if (size)
        memcpy(copy, b->audio, size);
    InstPackSlice slice = b->slice;
    slice.size = size;
    errno = 0;
    const int rc = inst_cues_decode(&slice, copy, b->payloads, payloads, cues, tracks);
    free(copy);
    return rc;
}

static int bank_text(const Bank *b, size_t size) {
    uint8_t *copy = malloc(size ? size : 1);
    CHECK(copy != nullptr);
    if (size)
        memcpy(copy, b->audio, size);
    InstPackSlice slice = b->slice;
    slice.size = size;
    char *text = nullptr;
    size_t length = 0;
    const int rc = inst_cues_bank_build(&slice, copy, b->payloads, 2, &text, &length);
    if (rc == 0)
        CHECK(text && strlen(text) == length);
    else
        CHECK(text == nullptr);
    free(text);
    free(copy);
    return rc;
}

static void refused(const Bank *b) {
    InstCueList cues = {0}, tracks = {0};
    CHECK(decode(b, b->size, 2, &cues, &tracks) == -1);
    CHECK(errno == EILSEQ);
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
}

static void valid_bank(void) {
    Bank b;
    bank_make(&b);
    InstCueList cues = {0}, tracks = {0};
    CHECK(decode(&b, b.size, 2, &cues, &tracks) == 0);
    CHECK(cues.count == SOUNDS && tracks.count == 1);
    CHECK(cues.rows[0].id == 3704 && cues.rows[0].loop && cues.rows[0].loop_end == 16);
    CHECK(cues.rows[0].release_us == 400000);
    CHECK(!strcmp(cues.rows[0].path, "audio/sfx/00000200.wav"));
    CHECK(tracks.rows[0].id == 52 && !tracks.rows[0].loop && tracks.rows[0].fade_ms == 100);
    char *text = nullptr;
    size_t size = 0;
    CHECK(inst_cues_build(&cues, &tracks, &text, &size) == 0);
    CHECK(strlen(text) == size && strstr(text, "\"tracks\":[{\"id\":52"));
    free(text);
    /* a list that already holds rows is not decoded into */
    CHECK(decode(&b, b.size, 2, &cues, &tracks) == -1 && errno == EINVAL);
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    inst_cue_free(&tracks); /* released twice and as nothing */
    inst_cue_free(nullptr);
    CHECK(bank_text(&b, b.size) == 0);
}

/* A sound with no envelope, or with a release past ten seconds, is no cue the game can stop. */
static void release_time(void) {
    Bank b;
    bank_make(&b);
    put_be32(b.audio + CONTAINER + 128, 0);
    refused(&b);
    bank_make(&b);
    put_be32(b.audio + CONTAINER + 216, 10000001);
    refused(&b);
}

static void truncated_and_damaged(void) {
    Bank b;
    bank_make(&b);
    for (size_t size = 0; size < b.size; ++size) {
        InstCueList cues = {0}, tracks = {0};
        CHECK(decode(&b, size, 2, &cues, &tracks) == -1);
        inst_cue_free(&cues);
        inst_cue_free(&tracks);
        if (size < b.song_keys - 12) /* the bank text ends before the song section */
            CHECK(bank_text(&b, size) == -1);
    }
    /* every byte in turn: the decoder answers or refuses, and stays inside the slice */
    static const uint8_t values[] = {0x00, 0x01, 0x7f, 0xff};
    for (size_t at = 0; at < b.size; ++at)
        for (size_t v = 0; v < sizeof values; ++v) {
            Bank damaged = b;
            damaged.audio[at] = values[v];
            InstCueList cues = {0}, tracks = {0};
            const int rc = decode(&damaged, damaged.size, 2, &cues, &tracks);
            CHECK(rc == 0 || rc == -1);
            inst_cue_free(&cues);
            inst_cue_free(&tracks);
        }
}

static void out_of_range_tables(void) {
    Bank b;
    bank_make(&b);
    Bank x = b;
    put_be32(x.audio, SLICE_AT + 23); /* the container overlaps the header */
    refused(&x);
    x = b;
    put_be32(x.audio + 12, SLICE_AT + AUDIO_SIZE + 1);
    put_be32(x.audio + 16, SLICE_AT + AUDIO_SIZE + 1);
    refused(&x);
    x = b;
    put_be16(x.audio + CONTAINER + 110, 0); /* an instrument with no sounds */
    refused(&x);
    x = b;
    put_be16(x.audio + CONTAINER + 110, 4097);
    refused(&x);
    x = b;
    put_be16(x.audio + x.record, 1); /* a sound past the table */
    refused(&x);
    x = b;
    put_be32(x.audio + CONTAINER + 112, 0); /* a sound the instrument leaves empty */
    refused(&x);
    x = b;
    put_be32(x.audio + CONTAINER + 164, 10); /* not whole frames */
    refused(&x);
    x = b;
    put_be32(x.audio + CONTAINER + 196, 17); /* the loop ends past the sample */
    refused(&x);
    x = b;
    put_be32(x.audio + x.group, INST_VOICE_RECORD_BYTES - 1); /* a stride shorter than a record */
    refused(&x);
    x = b;
    put_be32(x.audio + x.keys + 8, 0x8000); /* a key past a halfword */
    refused(&x);
    x = b;
    put_be32(x.audio + x.keys + 12, 1); /* keys out of order */
    refused(&x);
    x = b;
    put_be32(x.audio + x.weights + 8, 0x80000000u);
    refused(&x);
    x = b;
    put_be32(x.audio + x.keys + 4, 0); /* an empty key table */
    refused(&x);
    x = b;
    /* three counts that agree with each other and with nothing in the slice */
    put_be32(x.audio + x.keys + 4, 100000);
    put_be32(x.audio + x.weights + 4, 100000);
    put_be32(x.audio + x.index, 100000);
    refused(&x);
    x = b;
    /* a key table at the very end of the slice: every key reads from past it */
    pack_section(x.audio, x.keys - 28, 0, x.size);
    put_be32(x.audio + x.size + 4, 1000);
    put_be32(x.audio + x.weights + 4, 1000);
    put_be32(x.audio + x.index, 1000);
    x.size += 8;
    x.slice.size = x.size;
    refused(&x);
    x = b;
    put_be32(x.audio + x.song_keys + 4, 0x80000001u); /* twice the count wraps a word */
    refused(&x);
    x = b;
    put_be32(x.audio + x.song_header, 101); /* a volume over 100 percent */
    refused(&x);
    x = b;
    x.payloads[1].size = INST_SONG_HEADER_BYTES; /* a header with no sequence */
    refused(&x);
    x = b;
    x.payloads[1].size = AUDIO_SIZE; /* a sequence past the slice */
    refused(&x);
    x = b;
    x.payloads[0].kind = "sequence"; /* the sample has no file */
    refused(&x);
}

static void bad_arguments(void) {
    Bank b;
    bank_make(&b);
    InstCueList cues = {0}, tracks = {0};
    char *text = nullptr;
    size_t size = 0;
    CHECK(decode(&b, b.size, 0, &cues, &tracks) == -1 && errno == EINVAL);
    CHECK(inst_cues_decode(nullptr, b.audio, b.payloads, 2, &cues, &tracks) == -1);
    CHECK(inst_cues_decode(&b.slice, nullptr, b.payloads, 2, &cues, &tracks) == -1);
    CHECK(inst_cues_bank_build(&b.slice, b.audio, b.payloads, 0, &text, &size) == -1);
    CHECK(inst_cues_build(&cues, &tracks, &text, &size) == -1 && errno == EINVAL);
    CHECK(inst_cues_write(nullptr, &cues, &tracks, nullptr) == -1 && errno == EINVAL);
}

static void hostile_rows(void) {
    InstCueList list = {0};
    char longest[97];
    memset(longest, 'a', sizeof longest);
    longest[96] = 0;
    CHECK(inst_cue_add(&list, 1, longest, 1.0f, false) == -1 && errno == EINVAL);
    longest[95] = 0;
    CHECK(inst_cue_add(&list, 1, longest, 1.0f, false) == 0);
    static const char *const bad[] = {"a\"b", "a\\b", "a\nb", "\x01", "a\tb"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        CHECK(inst_cue_add(&list, 1, bad[i], 1.0f, false) == -1);
    CHECK(inst_cue_add(&list, 1, "a", -0.5f, false) == -1);
    CHECK(inst_cue_add(&list, 1, "a", NAN, false) == -1);
    CHECK(inst_cue_add(&list, 1, "a", INFINITY, false) == -1);
    CHECK(inst_cue_add(&list, 1, nullptr, 1.0f, false) == -1);
    CHECK(inst_cue_add(nullptr, 1, "a", 1.0f, false) == -1);
    CHECK(list.count == 1);
    /* a table without a required id is refused */
    InstCueList tracks = {0};
    CHECK(inst_cue_add(&tracks, INST_CUES_REQUIRED_TRACK, "t.mid", 1.0f, false) == 0);
    char *text = nullptr;
    size_t size = 0;
    CHECK(inst_cues_build(&list, &tracks, &text, &size) == -1 && errno == EILSEQ);
    CHECK(text == nullptr);
    inst_cue_free(&list);
    inst_cue_free(&tracks);
}

static void voices_songs_and_paths(void) {
    uint8_t record[INST_VOICE_RECORD_BYTES] = {0};
    uint8_t preset[INST_VOICE_PRESET_BYTES] = {0x7f, 0xc0}; /* a preset that is not a number */
    InstCue cue = {0};
    put_be16(record + 8, 0xffff);
    put_be16(record + 10, 0xffff);
    CHECK(inst_cue_voice(record, preset, 0, preset, 0, 127, &cue) == 0 && cue.gain > 0.9f);
    CHECK(inst_cue_voice(record, preset, 0, preset, 0, 128, &cue) == -1);
    record[15] = 91; /* past the curve */
    CHECK(inst_cue_voice(record, preset, 0, preset, 0, 127, &cue) == -1);
    record[15] = 0x80; /* -128 */
    CHECK(inst_cue_voice(record, preset, 0, preset, 0, 127, &cue) == -1);
    record[15] = 90;
    CHECK(inst_cue_voice(record, preset, 0, preset, 0, 127, &cue) == 0 && cue.gain == 0.0f);
    put_be16(record + 8, 0); /* preset 0 of none */
    CHECK(inst_cue_voice(record, preset, 0, preset, 0, 127, &cue) == -1);
    CHECK(inst_cue_voice(record, preset, 1, preset, 0, 127, &cue) == -1);
    put_be16(record + 8, 0xfffe);
    CHECK(inst_cue_voice(record, preset, 1, preset, 0, 127, &cue) == -1);
    put_be16(record + 8, 0xffff);
    put_be16(record + 10, 1);
    CHECK(inst_cue_voice(record, preset, 0, preset, 1, 127, &cue) == -1);

    uint8_t header[INST_SONG_HEADER_BYTES] = {0, 0, 0, 100, 0x7f, 0xc0}; /* fade is not a number */
    InstCue track = {0};
    CHECK(inst_cue_song(header, &track) == -1 && errno == EILSEQ);
    header[4] = 0x44; /* 800 seconds */
    header[5] = 0x48;
    CHECK(inst_cue_song(header, &track) == -1);
    header[4] = 0xbf; /* -1 second */
    header[5] = 0x80;
    CHECK(inst_cue_song(header, &track) == 0 && track.fade_ms == 100);
    header[0] = 0xff;
    CHECK(inst_cue_song(header, &track) == -1);

    char path[96];
    CHECK(inst_cues_sample_path(path, sizeof path, SIZE_MAX) == 0);
    CHECK(inst_cues_track_path(path, sizeof path, UINT32_MAX) == 0);
    CHECK(inst_cues_sample_path(path, 4, 0) == -1 && errno == EOVERFLOW);
    CHECK(inst_cues_track_path(path, 0, 0) == -1);
    CHECK(inst_cues_track_meta_path(nullptr, sizeof path, 0) == -1);
}

int main(void) {
    valid_bank();
    release_time();
    truncated_and_damaged();
    out_of_range_tables();
    bad_arguments();
    hostile_rows();
    voices_songs_and_paths();
    puts("packaging edges cues: PASS");
    return 0;
}
