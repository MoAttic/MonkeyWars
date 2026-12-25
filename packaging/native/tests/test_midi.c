/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../../tests/test_check.h"
#include "packaging/native/inst_midi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t d[512];
    size_t n;
} Seq;

static void add(Seq *s, const uint8_t *bytes, size_t n) {
    memcpy(s->d + s->n, bytes, n);
    s->n += n;
}

#define ADD(s, ...) add(s, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))

static void be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* A two track sequence with a tempo, a program change, notes with running status, a track id, a
 * loop back to the second note, a delta time that holds the byte 0xfe, and a copy marker that
 * repeats a note. */
static void make_sequence(Seq *s) {
    memset(s, 0, sizeof *s);
    s->n = 68;
    be32(s->d + 4 * 16, 480);
    be32(s->d, (uint32_t)s->n);
    ADD(s, 0x00, 0xff, 0x51, 0x07, 0xa1, 0x20);
    ADD(s, 0x00, 0xc0, 0x05);
    ADD(s, 0x00, 0x90, 0x3c, 0x64, 0x60);
    size_t target = s->n;
    ADD(s, 0x60, 0x3e, 0x64, 0x30); /* running status */
    ADD(s, 0x30, 0xff, 0x2e, 0x07, 0xff);
    ADD(s, 0x00, 0xff, 0x2d, 0x00, 0x02);
    size_t after = s->n + 4;
    uint8_t distance[4];
    be32(distance, (uint32_t)(after - target));
    add(s, distance, 4);
    ADD(s, 0x10, 0xff, 0x2f);
    be32(s->d + 4, (uint32_t)s->n);
    ADD(s, 0xfe, 0xfe, 0x00, 0x91, 0x40, 0x7f,
        0x10); /* a delta of 16128 ticks, the byte 0xfe written twice */
    ADD(s, 0x00, 0x91, 0x40, 0x7f, 0x10);
    ADD(s, 0xfe, 0x00, 0x05, 0x05); /* the last five bytes again */
    ADD(s, 0x08, 0xb1, 0x07, 0x50);
    ADD(s, 0x04, 0xff, 0x2f);
}

static bool has(const uint8_t *m, size_t n, const uint8_t *needle, size_t k) {
    for (size_t i = 0; i + k <= n; i++)
        if (!memcmp(m + i, needle, k))
            return true;
    return false;
}

/* A MIDI file of one track with a division of 480. */
static size_t one_track(uint8_t *out, const uint8_t *events, size_t n) {
    const uint8_t head[] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, 0, 1, 1, 0xe0, 'M', 'T', 'r', 'k'};
    memcpy(out, head, sizeof head);
    be32(out + sizeof head, (uint32_t)n);
    memcpy(out + sizeof head + 4, events, n);
    return sizeof head + 4 + n;
}

#define TRACK(out, ...) one_track(out, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))

static void hostile_files(void) {
    uint8_t mid[128], back[256], header[INST_SONG_HEADER_BYTES];

    /* two notes of one key overlap: the first note off ends the first note on */
    size_t n = TRACK(mid, 0x00, 0x90, 0x3c, 0x40, 0x0a, 0x90, 0x3c, 0x40, 0x0a, 0x80, 0x3c, 0x00, 0x14, 0x80,
                     0x3c, 0x00, 0x00, 0xff, 0x2f, 0x00);
    const uint8_t notes[] = {0x00, 0x90, 0x3c, 0x40, 0x14, 0x0a, 0x3c, 0x40, 0x1e, 0x1e, 0xff, 0x2f};
    Test_Check(!inst_midi_read(mid, n, sizeof back, back) && !memcmp(back + 68, notes, sizeof notes),
               "overlapping notes keep their own lengths");

    n = TRACK(mid, 0x00, 0xfe, 0x01, 0x01, 0x00, 0xff, 0x2f, 0x00);
    Test_Check(inst_midi_read(mid, n, sizeof back, back) != 0, "a system message is no channel event");

    /* a text event is left out, so its delta joins the next one past what a track can say */
    n = TRACK(mid, 0xff, 0xff, 0xff, 0x7f, 0xff, 0x01, 0x00, 0xff, 0xff, 0xff, 0x7f, 0xc0, 0x05, 0x00, 0xff, 0x2f,
              0x00);
    Test_Check(inst_midi_read(mid, n, sizeof back, back) != 0, "a delta too long for a track is refused");

    n = TRACK(mid, 0x00, 0xff, 0x2f, 0x00);
    be32(mid + 4, 0xfffffff8u);
    Test_Check(inst_midi_read(mid, n, sizeof back, back) != 0, "a header longer than the file is refused");

    const char *negative = "{\"volume\": -1, \"fade\": 0, \"extra\": 0}";
    Test_Check(inst_song_json_read(negative, strlen(negative), header) != 0, "a negative word is refused");
    const char *huge = "{\"volume\": 99999999999999999999999, \"fade\": 0, \"extra\": 0}";
    Test_Check(inst_song_json_read(huge, strlen(huge), header) != 0, "a word past every limit is refused");
}

int main(void) {
    hostile_files();
    Seq seq;
    make_sequence(&seq);
    uint8_t *plain, *kept;
    size_t plain_size, kept_size;
    Test_Check(!inst_midi_write(seq.d, seq.n, false, &plain, &plain_size),
               "write the plain MIDI file");
    Test_Check(!inst_midi_write(seq.d, seq.n, true, &kept, &kept_size),
               "write the MIDI file that keeps the sequence");
    Test_Check(!memcmp(plain, "MThd", 4) && plain[9] == 1 && plain[11] == 2 && plain[12] == 0x01 &&
                   plain[13] == 0xe0,
               "a format 1 file of two tracks and the division");
    Test_Check(kept_size > plain_size, "the kept file carries the sequence");
    Test_Check(has(plain, plain_size, (const uint8_t[]){0xff, 0x51, 0x03, 0x07, 0xa1, 0x20}, 6),
               "the tempo is a MIDI tempo");
    Test_Check(has(plain, plain_size, (const uint8_t[]){0x90, 0x3c, 0x64}, 3) &&
                   has(plain, plain_size, (const uint8_t[]){0x80, 0x3c, 0x40}, 3),
               "a note is a note on and a note off");

    /* the file as written reads back to the original bytes, copy markers and all */
    uint8_t back[512];
    memset(back, 0xaa, sizeof back);
    Test_Check(!inst_midi_read(kept, kept_size, seq.n, back), "read the kept file back");
    Test_Check(!memcmp(back, seq.d, seq.n),
               "an unchanged file gives the original sequence byte for byte");
    Test_Check(!inst_midi_read(kept, kept_size, seq.n + 20, back) && !memcmp(back, seq.d, seq.n) &&
                   !back[seq.n + 19],
               "a sequence with room to spare is padded with zeros");

    /* a file without the kept sequence is encoded again and says the same in MIDI */
    Test_Check(inst_midi_read(plain, plain_size, 68 + 5, back) != 0,
               "an encoding that does not fit its room is refused");
    Test_Check(!inst_midi_read(plain, plain_size, sizeof back, back), "read the plain file");
    uint8_t *again;
    size_t again_size;
    Test_Check(!inst_midi_write(back, sizeof back, false, &again, &again_size),
               "the encoded sequence is sound");
    Test_Check(again_size == plain_size && !memcmp(again, plain, plain_size),
               "the encoded sequence is the same music as the original");
    free(again);

    /* an edit: the first note moves up a semitone */
    uint8_t *edit = malloc(plain_size);
    Test_Check(edit != NULL, "allocate the edit");
    memcpy(edit, plain, plain_size);
    for (size_t i = 0; i + 1 < plain_size; i++)
        if (edit[i] == 0x90 && edit[i + 1] == 0x3c)
            edit[i + 1] = 0x3d;
    Test_Check(!inst_midi_read(edit, plain_size, sizeof back, back), "read the edited file");
    Test_Check(!inst_midi_write(back, sizeof back, false, &again, &again_size) &&
                   has(again, again_size, (const uint8_t[]){0x90, 0x3d, 0x64}, 3) &&
                   !has(again, again_size, (const uint8_t[]){0x90, 0x3c, 0x64}, 3),
               "the edit reaches the sequence");
    free(again);
    free(edit);

    /* files that are not songs are refused */
    Test_Check(inst_midi_read((const uint8_t *)"not a MIDI file at all", 22, sizeof back, back) !=
                   0,
               "garbage is refused");
    Test_Check(inst_midi_read(plain, plain_size / 2, sizeof back, back) != 0,
               "a cut off file is refused");
    Test_Check(inst_midi_write(seq.d, 40, false, &again, &again_size) != 0,
               "a cut off sequence is refused");
    free(plain);
    free(kept);

    /* the header words as JSON */
    const uint8_t header[INST_SONG_HEADER_BYTES] = {0x00, 0x00, 0x01, 0x2c, 0x00, 0x7f, 0x00, 0x01};
    uint8_t got[INST_SONG_HEADER_BYTES];
    char *json;
    size_t json_size;
    Test_Check(!inst_song_json_write(header, &json, &json_size) && strstr(json, "\"volume\": 300") &&
                   strstr(json, "\"fade\": 127"),
               "write the JSON");
    Test_Check(!inst_song_json_read(json, json_size, got) && !memcmp(got, header, sizeof header),
               "the JSON gives the header words back");
    free(json);
    const char *bad = "{\"volume\": 1, \"fade\": 70000, \"extra\": 0}";
    Test_Check(inst_song_json_read(bad, strlen(bad), got) != 0, "a fade that does not fit is refused");
    const char *old = "{\"tempo\": 60, \"volume\": 16416, \"extra\": 0}";
    Test_Check(inst_song_json_read(old, strlen(old), got) != 0, "the mislabelled words of an older pack are refused");

    /* a song whose only loop is counted ends, one with a loop without end does not */
    Test_Check(inst_midi_loops(seq.d, seq.n) == 0, "a counted loop ends");
    for (size_t i = 0; i + 4 < seq.n; i++)
        if (seq.d[i] == 0xff && seq.d[i + 1] == 0x2d)
            seq.d[i + 2] = seq.d[i + 3] = 255;
    Test_Check(inst_midi_loops(seq.d, seq.n) == 1, "255 in both count bytes loops without end");
    Test_Check(inst_midi_loops(seq.d, 40) == -1, "a cut off sequence is refused");
    puts("midi: ok");
    return 0;
}
