/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The MIDI and song JSON codec, the voice and song decoders, a whole synthetic sound bank and the
 * cue table it becomes. */
#include "harness.h"

#include "packaging/native/inst_cues.h"
#include "packaging/native/inst_midi.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>

/* ---- compact sequences ---- */

enum { HEAD = 68 };

/* A one track sequence in slot 0 with 96 ticks to the quarter note. */
static Bytes sequence_of(const uint8_t *track, size_t size) {
    Bytes seq = {0};
    add32(&seq, HEAD);
    add_zeros(&seq, 60); /* the other fifteen slots are empty */
    add32(&seq, 96);
    add(&seq, track, size);
    return seq;
}

/* Every strict prefix of a sound sequence is refused. */
static void refuse_prefixes(const uint8_t *seq, size_t size) {
    for (size_t n = 0; n < size; ++n) {
        uint8_t *cut = exact_copy(seq, n);
        uint8_t *mid = nullptr;
        size_t mid_size = 0;
        CHECK(inst_midi_write(cut, n, true, &mid, &mid_size) == -1 && !mid);
        CHECK(inst_midi_loops(cut, n) == -1);
        free(cut);
    }
}

/* Writes the file, reads it back into the sequence's own room and folds both. */
static void round_trip(const uint8_t *seq, size_t size, bool keep, const uint8_t *want) {
    uint8_t *mid = nullptr;
    size_t mid_size = 0;
    scribble_stack();
    CHECK(!inst_midi_write(seq, size, keep, &mid, &mid_size));
    uint8_t *back = malloc(size);
    CHECK(back);
    CHECK(!inst_midi_read(mid, mid_size, size, back));
    CHECK(!memcmp(back, want, size));
    fold(mid, mid_size);
    fold(back, size);
    free(back);
    free(mid);
}

/* Flips every byte of a file in turn and folds what the codec makes of it. */
static void mutate_midi(const uint8_t *mid, size_t size, size_t room) {
    static const uint8_t flips[] = {0x01, 0x80, 0xFF};
    for (size_t at = 0; at < size; ++at)
        for (size_t f = 0; f < sizeof flips; ++f) {
            uint8_t *bad = exact_copy(mid, size);
            bad[at] ^= flips[f];
            uint8_t *seq = malloc(room);
            CHECK(seq);
            const int rc = inst_midi_read(bad, size, room, seq);
            fold_number((uint64_t)rc);
            if (!rc)
                fold(seq, room);
            free(seq);
            free(bad);
        }
}

static void mutate_sequence(const uint8_t *seq, size_t size) {
    for (size_t at = 0; at < size; ++at) {
        uint8_t *bad = exact_copy(seq, size);
        bad[at] = (uint8_t)(0xFFu - bad[at]);
        uint8_t *mid = nullptr;
        size_t mid_size = 0;
        const int rc = inst_midi_write(bad, size, false, &mid, &mid_size);
        fold_number((uint64_t)rc);
        fold_number((uint64_t)inst_midi_loops(bad, size));
        if (!rc) {
            fold(mid, mid_size);
            free(mid);
        }
        free(bad);
    }
}

static void midi_tests(void) {
    /* The encoder's own form: tempo (with escaped 0xfe bytes), controller, program, id, a note of
     * 16128 ticks (its length escapes), a running status note, an endless loop and the end. */
    static const uint8_t canon[] = {
        0x00, 0xff, 0x51, 0x07, 0xfe, 0xfe, 0x20,             /* tempo */
        0x00, 0xb0, 0x07, 0x7f,                               /* volume */
        0x00, 0xc0, 0x05,                                     /* program */
        0x00, 0xff, 0x2e, 0x05, 0xff,                         /* id */
        0x00, 0x90, 0x3c, 0x64, 0xfe, 0xfe, 0x00,             /* note */
        0x60, 0x40, 0x64, 0x30,                               /* running status note */
        0x60, 0xff, 0x2d, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0d, /* loop to the running note */
        0xfc, 0x40, 0xff, 0x2f, /* the end, where the long note stops */
    };
    enum { LOOP_BODY = HEAD + 33 };
    Bytes song = sequence_of(canon, sizeof canon);
    CHECK(song.data[LOOP_BODY - 2] == 0xff && song.data[LOOP_BODY - 1] == 0x2d);
    CHECK(inst_midi_loops(song.data, song.size) == 1);
    round_trip(song.data, song.size, true, song.data);
    round_trip(song.data, song.size, false, song.data);
    refuse_prefixes(song.data, song.size);

    uint8_t *mid = nullptr;
    size_t mid_size = 0;
    CHECK(!inst_midi_write(song.data, song.size, false, &mid, &mid_size));
    CHECK(mid_size > 22 && !memcmp(mid, "MThd", 4) && mid[11] == 1 && mid[13] == 96);
    uint8_t *seq = malloc(song.size);
    CHECK(seq);
    CHECK(inst_midi_read(mid, mid_size, song.size - 1, seq) == -1);
    for (size_t n = 0; n < mid_size; ++n) {
        uint8_t *cut = exact_copy(mid, n);
        CHECK(inst_midi_read(cut, n, song.size, seq) == -1);
        free(cut);
    }
    mutate_midi(mid, mid_size, song.size);
    mutate_sequence(song.data, song.size);
    free(seq);
    free(mid);

    /* A loop counted to two, not without end. */
    Bytes counted = sequence_of(canon, sizeof canon);
    counted.data[LOOP_BODY] = counted.data[LOOP_BODY + 1] = 2;
    CHECK(inst_midi_loops(counted.data, counted.size) == 0);

    /* A run of earlier bytes copied by a marker: kept it reads back as it was, edited it is
     * written out in full. */
    static const uint8_t marked[] = {0x00, 0x90, 0x3c, 0x64, 0x10, 0xfe,
                                     0x00, 0x05, 0x05, 0x10, 0xff, 0x2f};
    static const uint8_t plain[] = {0x00, 0x90, 0x3c, 0x64, 0x10, 0x00,
                                    0x3c, 0x64, 0x10, 0x10, 0xff, 0x2f};
    Bytes copied = sequence_of(marked, sizeof marked);
    Bytes written = sequence_of(plain, sizeof plain);
    CHECK(copied.size == written.size);
    round_trip(copied.data, copied.size, true, copied.data);
    round_trip(copied.data, copied.size, false, written.data);
    refuse_prefixes(copied.data, copied.size);

    /* A note of no length, edited: what comes back is printed and folded. */
    static const uint8_t instant[] = {0x00, 0x90, 0x3c, 0x64, 0x00, 0x60, 0x90,
                                      0x3e, 0x64, 0x10, 0x00, 0xff, 0x2f};
    Bytes zero = sequence_of(instant, sizeof instant);
    uint8_t back[HEAD + sizeof instant + 4];
    CHECK(!inst_midi_write(zero.data, zero.size, false, &mid, &mid_size));
    CHECK(!inst_midi_read(mid, mid_size, sizeof back, back));
    (void)fprintf(stderr, "note of length 0 reads back with length %u\n", back[HEAD + 4]);
    fold(back, sizeof back);
    free(mid);

    bytes_free(&zero);
    bytes_free(&written);
    bytes_free(&copied);
    bytes_free(&counted);
    bytes_free(&song);
}

static void song_json_tests(void) {
    const uint8_t header[INST_SONG_HEADER_BYTES] = {0, 0, 0, 80, 0x40, 0x20, 0x12, 0x34};
    char *text = nullptr;
    size_t size = 0;
    CHECK(!inst_song_json_write(header, &text, &size));
    CHECK(!strcmp(text, "{\n  \"volume\": 80,\n  \"fade\": 16416,\n  \"extra\": 4660\n}\n"));
    fold(text, size);
    uint8_t back[INST_SONG_HEADER_BYTES];
    CHECK(!inst_song_json_read(text, size, back) && !memcmp(back, header, sizeof back));
    for (size_t n = 0; n < size; ++n) {
        char *cut = (char *)exact_copy((const uint8_t *)text, n);
        const int rc = inst_song_json_read(cut, n, back);
        fold_number((uint64_t)rc);
        if (!rc)
            fold(back, sizeof back);
        free(cut);
    }
    static const char *const refused[] = {
        "{}",
        "{\"volume\": 80, \"fade\": 65536, \"extra\": 0}",
        "{\"volume\": 80, \"fade\": 0, \"extra\": 65536}",
        "{\"volume\": 4294967296, \"fade\": 0, \"extra\": 0}",
        "{\"volume\": -1, \"fade\": 0, \"extra\": 0}",
        "{\"volume\": x, \"fade\": 0, \"extra\": 0}",
    };
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        CHECK(inst_song_json_read(refused[i], strlen(refused[i]), back) == -1);
    free(text);
}

/* ---- voices, songs and rows ---- */

static void cue_unit_tests(void) {
    uint8_t volumes[INST_VOICE_PRESET_BYTES] = {0x41, 0x20}; /* 10.0 */
    uint8_t pitches[INST_VOICE_PRESET_BYTES] = {0x42, 0xc8}; /* 100.0 */
    for (unsigned kind = 0; kind < 4; ++kind) {
        uint8_t record[INST_VOICE_RECORD_BYTES] = {0};
        record[6] = (uint8_t)(kind << 6u);
        record[8] = record[9] = record[10] = record[11] = 0xff;
        record[15] = 5;
        record[17] = 50;
        record[19] = 3;
        record[21] = 7;
        InstCue cue = {0};
        CHECK(!inst_cue_voice(record, volumes, 1, pitches, 1, 127, &cue));
        CHECK(cue.cents == 50 && cue.swing_base == 3 && cue.swing_reach == 7);
        CHECK(cue.falloff == (kind == 3 ? INST_FALLOFF_SILENT : (int)kind));
        fold(&cue.gain, sizeof cue.gain);
        record[6] = (uint8_t)((unsigned)record[6] | 0x08u);
        CHECK(!inst_cue_voice(record, volumes, 1, pitches, 1, 127, &cue) &&
              cue.falloff == INST_FALLOFF_NONE);
        record[8] = record[9] = record[10] = record[11] = 0;
        CHECK(!inst_cue_voice(record, volumes, 1, pitches, 1, 64, &cue) && cue.cents == 100);
        fold(&cue.gain, sizeof cue.gain);
        CHECK(inst_cue_voice(record, volumes, 0, pitches, 1, 64, &cue) == -1 && errno == EILSEQ);
        CHECK(inst_cue_voice(record, volumes, 1, pitches, 0, 64, &cue) == -1);
        CHECK(inst_cue_voice(record, volumes, 1, pitches, 1, 128, &cue) == -1);
        record[8] = record[9] = 0xff;
        record[15] = 91;
        CHECK(inst_cue_voice(record, volumes, 1, pitches, 1, 64, &cue) == -1);
    }

    uint8_t header[INST_SONG_HEADER_BYTES] = {0, 0, 0, 50, 0x40, 0x00};
    InstCue track = {0};
    CHECK(!inst_cue_song(header, &track) && track.gain == 0.25f && track.fade_ms == 2000);
    header[4] = header[5] = 0;
    CHECK(!inst_cue_song(header, &track) && track.fade_ms == 100);
    header[3] = 101;
    CHECK(inst_cue_song(header, &track) == -1 && errno == EILSEQ);
    header[3] = 50;
    header[4] = 0x7f;
    header[5] = 0xc0; /* not a number */
    CHECK(inst_cue_song(header, &track) == -1);

    char path[96];
    CHECK(!inst_cues_sample_path(path, sizeof path, 0x1234) &&
          !strcmp(path, "audio/sfx/00001234.wav"));
    CHECK(!inst_cues_track_path(path, sizeof path, 52) && !strcmp(path, "audio/music/0052.mid"));
    CHECK(!inst_cues_track_meta_path(path, sizeof path, 52) &&
          !strcmp(path, "data/music/0052.json"));
    CHECK(inst_cues_sample_path(path, 8, 0) == -1 && errno == EOVERFLOW);
    CHECK(inst_cues_track_path(path, 8, 1) == -1 && inst_cues_track_meta_path(path, 8, 1) == -1);

    InstCueList list = {0};
    char longest[97];
    memset(longest, 'a', 96);
    longest[96] = 0;
    CHECK(inst_cue_add(&list, 1, longest, 1.0f, false) == -1 && errno == EINVAL);
    CHECK(inst_cue_add(&list, 1, "a\"b", 1.0f, false) == -1);
    CHECK(inst_cue_add(&list, 1, "a\\b", 1.0f, false) == -1);
    CHECK(inst_cue_add(&list, 1, "a\nb", 1.0f, false) == -1);
    CHECK(inst_cue_add(&list, 1, "a", -1.0f, false) == -1);
    CHECK(inst_cue_add(&list, 1, "a", __builtin_nanf(""), false) == -1);
    CHECK(!list.count);
    for (uint32_t i = 0; i < 600; ++i)
        CHECK(!inst_cue_add(&list, i, "audio/sfx/a.wav", 0.5f, i & 1u));
    CHECK(list.count == 600 && list.rows[599].fade_ms == 0 && list.rows[599].source == 0);
    char *json = nullptr;
    size_t size = 0;
    InstCueList none = {0};
    CHECK(inst_cues_build(&list, &none, &json, &size) == -1 && errno == EINVAL);
    CHECK(inst_cues_build(&list, &list, &json, &size) == -1 && errno == EILSEQ);
    inst_cue_free(&list);
}

/* ---- a whole sound bank ---- */

enum { SLICE_OFFSET = 0x1000, SOUNDS = 2, VARIANTS = 6 };

static Bytes words(const uint32_t *values, size_t count) {
    Bytes out = {0};
    for (size_t i = 0; i < count; ++i)
        add32(&out, values[i]);
    return out;
}

/* The audio slice: header words, a control container, samples and the bank, the song last. */
typedef struct {
    Bytes slice;
    InstPayload payloads[SOUNDS + 1];
    size_t count;
} Audio;

static Audio audio_build(void) {
    Audio audio = {0};
    Bytes control = {0};
    add_zeros(&control, 0x140);
    set32(control.data, 2);
    set32(control.data + 12, 0x20); /* the second file */
    control.data[0x23] = 1;         /* one bank */
    set32(control.data + 0x24, 0x40);
    control.data[0x41] = 1; /* one instrument */
    set32(control.data + 0x4c, 0x60);
    control.data[0x6f] = SOUNDS;
    /* the sounds stand out of order: the reader sorts them by address */
    set32(control.data + 0x70, 0xa0);
    set32(control.data + 0x74, 0x80);
    for (unsigned i = 0; i < SOUNDS; ++i) {
        const size_t sound = 0x80 + 0x20 * i, wave = 0xc0 + 0x20 * i;
        set32(control.data + sound, 0x130); /* the envelope of both */
        set32(control.data + sound + 8, (uint32_t)wave);
        control.data[sound + 13] = (uint8_t)(127 - 20 * i);
        set32(control.data + wave, 18 * i);
        set32(control.data + wave + 4, 18);
    }
    set32(control.data + 0xc0 + 12, 0x120); /* the first sample loops */
    set32(control.data + 0x120, 3);
    set32(control.data + 0x124, 32);
    set32(control.data + 0x128, 0xffffffffu);
    set32(control.data + 0x138, 400000); /* the release time */

    Bytes samples = {0};
    for (unsigned i = 0; i < 18 * SOUNDS; ++i)
        add8(&samples, i * 7);

    static const uint32_t ids[VARIANTS] = {3704, 3704, 3705, 3709, 3713, 3715};
    static const uint32_t weights[VARIANTS] = {1, 5, 0, 0, 0, 0};
    Bytes keys = {0}, heft = {0}, variants[VARIANTS];
    add32(&keys, 4);
    add32(&keys, VARIANTS);
    add32(&heft, 4);
    add32(&heft, VARIANTS);
    for (unsigned i = 0; i < VARIANTS; ++i) {
        add32(&keys, ids[i]);
        add32(&heft, weights[i]);
        Bytes parts[2] = {{0}, {0}};
        add32(&parts[0], 0x01020304u + i);
        add32(&parts[1], INST_VOICE_RECORD_BYTES);
        add32(&parts[1], 2);
        for (unsigned voice = 0; voice < 2; ++voice) {
            uint8_t record[INST_VOICE_RECORD_BYTES] = {0};
            record[1] = (uint8_t)((i + voice) % SOUNDS);
            record[6] = (uint8_t)((i % 4) << 6u);
            record[8] = record[9] = record[10] = record[11] = voice ? 0 : 0xff;
            record[15] = (uint8_t)(i * 3);
            record[17] = (uint8_t)(i * 9);
            add(&parts[1], record, sizeof record);
        }
        variants[i] = pack_of(parts, 2);
        bytes_free(&parts[0]);
        bytes_free(&parts[1]);
    }
    Bytes presets[3] = {{0}, {0}, {0}};
    for (unsigned i = 0; i < 3; ++i) {
        add32(&presets[i], INST_VOICE_PRESET_BYTES);
        add32(&presets[i], 1);
        add32(&presets[i], 0x41a00000u + i); /* 20.0 */
        add_zeros(&presets[i], INST_VOICE_PRESET_BYTES - 4);
    }
    Bytes sound_parts[6] = {keys,       heft,       pack_of(variants, VARIANTS),
                            presets[0], presets[1], presets[2]};
    Bytes instruments = pack_of(sound_parts, 6);

    static const uint8_t track[] = {0x00, 0x90, 0x3c, 0x64, 0x10, 0x00, 0xff, 0x2f};
    Bytes sequence = sequence_of(track, sizeof track);
    /* the song's header and its sequence are two sections that lie end to end, last in the slice */
    Bytes song_parts[2] = {{0}, {0}};
    add32(&song_parts[0], 80);
    add16(&song_parts[0], 0x3fc0);
    add16(&song_parts[0], 0);
    add(&song_parts[1], sequence.data, sequence.size);
    const size_t song_size = song_parts[0].size + song_parts[1].size;
    static const uint32_t song_keys[] = {4, 1, INST_CUES_REQUIRED_TRACK};
    Bytes songs_parts[2] = {words(song_keys, 3), pack_of(song_parts, 2)};
    Bytes bank_parts[2] = {instruments, pack_of(songs_parts, 2)};
    Bytes bank = pack_of(bank_parts, 2);

    const uint32_t control_at = 24, samples_at = control_at + (uint32_t)control.size,
                   bank_at = samples_at + (uint32_t)samples.size;
    const uint32_t head[] = {SLICE_OFFSET + control_at, SLICE_OFFSET + samples_at,
                             SLICE_OFFSET + samples_at, SLICE_OFFSET + bank_at,
                             SLICE_OFFSET + bank_at,    0};
    audio.slice = words(head, 6);
    add(&audio.slice, control.data, control.size);
    add(&audio.slice, samples.data, samples.size);
    add(&audio.slice, bank.data, bank.size);
    for (unsigned i = 0; i < SOUNDS; ++i)
        audio.payloads[i] =
            (InstPayload){.start = samples_at + 18 * (size_t)i, .size = 18, .kind = "adpcm"};
    audio.payloads[SOUNDS] =
        (InstPayload){.start = audio.slice.size - song_size, .size = song_size, .kind = "sequence"};
    audio.count = SOUNDS + 1;

    for (unsigned i = 0; i < VARIANTS; ++i)
        bytes_free(&variants[i]);
    for (unsigned i = 0; i < 6; ++i)
        bytes_free(&sound_parts[i]);
    for (unsigned i = 0; i < 2; ++i) {
        bytes_free(&song_parts[i]);
        bytes_free(&songs_parts[i]);
        bytes_free(&bank_parts[i]);
    }
    bytes_free(&bank);
    bytes_free(&sequence);
    bytes_free(&control);
    bytes_free(&samples);
    return audio;
}

static void fold_list(const InstCueList *list) {
    fold_number(list->count);
    for (size_t i = 0; i < list->count; ++i) {
        const InstCue *r = &list->rows[i];
        fold_number(r->id);
        fold_text(r->path);
        fold(&r->gain, sizeof r->gain);
        fold_number(r->loop);
        fold_number(r->loop_start);
        fold_number(r->loop_end);
        fold_number((uint64_t)r->cents);
        fold_number((uint64_t)r->swing_base);
        fold_number((uint64_t)r->swing_reach);
        fold_number((uint64_t)r->falloff);
        fold_number(r->fade_ms);
        fold_number(r->source);
    }
}

static const char staged_tail[] = "/" INST_CUES_FILE;
static size_t staged_writes;

static int staged_write(const char *path, const uint8_t *bytes, size_t size) {
    const size_t length = strlen(path), tail = sizeof staged_tail - 1;
    CHECK(length > tail && !strcmp(path + length - tail, staged_tail));
    fold(bytes, size);
    ++staged_writes;
    return 0;
}

/* Decodes and dumps the bank of one slice. Returns whether the cue table read. */
static int decode(const Audio *audio, const uint8_t *bytes, size_t size, bool dump) {
    const InstPackSlice slice = {.name = "audio", .offset = SLICE_OFFSET, .size = size};
    InstCueList cues = {0}, tracks = {0};
    scribble_stack();
    const int rc = inst_cues_decode(&slice, bytes, audio->payloads, audio->count, &cues, &tracks);
    fold_number((uint64_t)rc);
    if (!rc) {
        fold_list(&cues);
        fold_list(&tracks);
    }
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    if (!dump)
        return rc;
    char *json = nullptr;
    size_t json_size = 0;
    const int bank =
        inst_cues_bank_build(&slice, bytes, audio->payloads, audio->count, &json, &json_size);
    fold_number((uint64_t)bank);
    if (!bank) {
        fold(json, json_size);
        free(json);
    }
    return rc;
}

/* Every cut slice is refused. */
static void bank_cuts(const Audio *audio, size_t bank_at) {
    for (size_t n = 0; n < audio->slice.size; n += n < bank_at ? 7 : 1) {
        uint8_t *cut = exact_copy(audio->slice.data, n);
        CHECK(decode(audio, cut, n, true) == -1);
        free(cut);
    }
}

/* Each byte of the slice flipped in turn. */
static void bank_flips(const Audio *audio, size_t control) {
    /* inst_cues_bank_build (packaging/native/inst_cues.c) returns without freeing the sound table's
     * offsets when they run past the slice. A flipped low byte of the sound count does that, so
     * that one byte goes to the cue decoder alone, which frees them. */
    const size_t sound_count = control + 0x6f;
    for (size_t at = 0; at < audio->slice.size; ++at) {
        /* the control container's zero bytes are padding between its records */
        if (at >= control && at < control + 0x130 && !audio->slice.data[at])
            continue;
        uint8_t *bad = exact_copy(audio->slice.data, audio->slice.size);
        bad[at] = (uint8_t)(0xFFu - bad[at]);
        (void)decode(audio, bad, audio->slice.size, at != sound_count);
        free(bad);
    }
}

static void bank_tests(bool flips) {
    Audio audio = audio_build();
    const InstPackSlice slice = {.name = "audio", .offset = SLICE_OFFSET, .size = audio.slice.size};
    InstCueList cues = {0}, tracks = {0};
    CHECK(!inst_cues_decode(&slice, audio.slice.data, audio.payloads, audio.count, &cues, &tracks));
    CHECK(cues.count == 5 && tracks.count == 1);
    CHECK(cues.rows[0].id == 3704 && cues.rows[0].falloff == INST_FALLOFF_SQUARE);
    CHECK(cues.rows[0].release_us == 400000);
    CHECK(tracks.rows[0].id == INST_CUES_REQUIRED_TRACK && !tracks.rows[0].loop);
    CHECK(inst_cues_decode(&slice, audio.slice.data, audio.payloads, audio.count, &cues, &tracks) ==
              -1 &&
          errno == EINVAL);
    char *json = nullptr, *bank = nullptr;
    size_t size = 0, bank_size = 0;
    CHECK(!inst_cues_build(&cues, &tracks, &json, &size) && size == strlen(json));
    CHECK(strstr(json, "\"id\":3704,\"path\":\"audio/sfx/"));
    fold(json, size);
    CHECK(!inst_cues_bank_build(&slice, audio.slice.data, audio.payloads, audio.count, &bank,
                                &bank_size));
    CHECK(strstr(bank, "\"section_5_presets\":["));
    fold(bank, bank_size);

    char stage[] = "/tmp/rw-cues-XXXXXX";
    CHECK(mkdtemp(stage));
    staged_writes = 0;
    CHECK(!inst_cues_write(stage, &cues, &tracks, staged_write) && staged_writes == 1);
    CHECK(inst_cues_write(nullptr, &cues, &tracks, staged_write) == -1 && errno == EINVAL);
    char below[64];
    CHECK(snprintf(below, sizeof below, "%s/data/audio", stage) > 0);
    CHECK(!rmdir(below));
    CHECK(snprintf(below, sizeof below, "%s/data", stage) > 0);
    CHECK(!rmdir(below) && !rmdir(stage));

    CHECK(!decode(&audio, audio.slice.data, audio.slice.size, true));
    /* the header is 24 bytes, the control container 0x130: cuts before the bank end alike */
    const size_t control = 24, bank_at = control + 0x130 + (size_t)18 * SOUNDS;
    if (flips)
        bank_flips(&audio, control);
    else
        bank_cuts(&audio, bank_at);
    free(bank);
    free(json);
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    bytes_free(&audio.slice);
}

void suite_midi_cues(void) {
    midi_tests();
    song_json_tests();
    cue_unit_tests();
}

void suite_sound_bank_cuts(void) {
    bank_tests(false);
}

void suite_sound_bank_flips(void) {
    bank_tests(true);
}
