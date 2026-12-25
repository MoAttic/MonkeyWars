/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module MIDI renderer determinism: a multi channel song with every message the player acts on,
 * loop boundaries and the order in which notes are stolen.
 */
#include <string.h>

#include "det.h"
#include "motech/status.h"

typedef struct Tune {
    size_t block;
    size_t frames;
    uint8_t velocity, bend, program;
    uint32_t tempo;
    bool loop;
} Tune;

static const Tune TUNE = {
    .block = 256, .frames = 5000, .velocity = 100, .bend = 80, .program = 1, .tempo = 90000};

/** Renders a player into both buses and folds them into the digest. */
static void render(S_MidiPlayer *player, uint64_t *hash, size_t frames, size_t block) {
    static float mix[1024 * 2], send[1024];
    CHECK(block <= 1024);
    while (frames > 0) {
        const size_t n = frames < block ? frames : block;
        memset(mix, 0, sizeof mix);
        memset(send, 0, sizeof send);
        S_MidiRender(player, mix, send, n, 0.75f);
        /* one frame at a time, so the digest does not depend on where the blocks are cut */
        for (size_t i = 0; i < n; i++) {
            det_digest(hash, &mix[i * 2], 2 * sizeof mix[0]);
            det_digest(hash, &send[i], sizeof send[0]);
        }
        frames -= n;
    }
}

static uint64_t play_tune(const void *arg) {
    const Tune *t = arg;
    S_MidiBank *bank = det_bank();
    static DetSmf smf;
    det_smf_begin(&smf, 3);
    det_smf_track(&smf);
    det_smf_tempo(&smf, 0, 100000);
    det_smf_tempo(&smf, 48, t->tempo);
    det_smf_tempo(&smf, 120, 70000);
    det_smf_end(&smf, 192);
    det_smf_track(&smf);
    det_smf_message(&smf, 0, 0xb0, 91, 80);
    det_smf_message(&smf, 0, 0xc1, t->program, 0);
    det_smf_note(&smf, 0, 0, 60, t->velocity, 40);
    det_smf_note(&smf, 45, 1, 67, 90, 60);
    det_smf_message(&smf, 110, 0xe1, 0, t->bend);
    det_smf_message(&smf, 115, 0xb1, 7, 90);
    det_smf_message(&smf, 118, 0xb1, 10, 20);
    det_smf_message(&smf, 122, 0xb1, 11, 100);
    det_smf_note(&smf, 125, 1, 67, 70, 50);
    det_smf_message(&smf, 180, 0xb1, 123, 0);
    det_smf_end(&smf, 192);
    det_smf_track(&smf);
    det_smf_note(&smf, 0, 9, 40, 110, 12);
    det_smf_note(&smf, 24, 2, 48, 100, 24);
    det_smf_message(&smf, 50, 0xa2, 48, 30);
    det_smf_message(&smf, 52, 0xd2, 70, 0);
    det_smf_loop(&smf, 96, 0, 0);
    det_smf_end(&smf, 96);
    S_MidiSong *song = det_smf_song(&smf, bank);
    S_MidiPlayer *player = S_MidiPlayerCreate(DET_RATE);
    CHECK(player && S_MidiPlayerStart(player, song, t->loop) == MOTECH_OK);
    uint64_t hash = DET_SEED;
    render(player, &hash, t->frames, t->block);
    /* the third track loops without end, so the song outlives its length whether or not it is asked
     * to repeat */
    CHECK(S_MidiPlayerActive(player));
    S_MidiPlayerStop(player);
    CHECK(!S_MidiPlayerActive(player));
    CHECK(S_MidiPlayerStart(player, song, t->loop) == MOTECH_OK);
    render(player, &hash, 1000, t->block);
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
    S_MidiBankFree(bank);
    return hash;
}

static void check_tune(void) {
    const uint64_t base = det_poisoned(play_tune, &TUNE);
    static const size_t blocks[] = {1, 37, 1024};
    for (size_t i = 0; i < 3; i++) {
        Tune cut = TUNE;
        cut.block = blocks[i];
        CHECK(det_poisoned(play_tune, &cut) == base);
    }
    Tune other = TUNE;
    other.velocity = 99;
    CHECK(det_poisoned(play_tune, &other) != base);
    other = TUNE;
    other.bend = 81;
    CHECK(det_poisoned(play_tune, &other) != base);
    other = TUNE;
    other.program = 0;
    CHECK(det_poisoned(play_tune, &other) != base);
    other = TUNE;
    other.tempo = 91000;
    CHECK(det_poisoned(play_tune, &other) != base);
}

typedef struct Loop {
    uint8_t repeats; /* of the marked file, 0 for the file written out in full */
    size_t copies;
    bool restart;
} Loop;

/** A bar of two notes, repeated by the loop mark or written out. */
static uint64_t play_bars(const void *arg) {
    const Loop *loop = arg;
    S_MidiBank *bank = det_bank();
    static DetSmf smf;
    det_smf_begin(&smf, 1);
    det_smf_track(&smf);
    det_smf_tempo(&smf, 0, 50000);
    const uint32_t bars = loop->repeats ? 1u : (uint32_t)loop->copies;
    for (uint32_t bar = 0; bar < bars; bar++) {
        det_smf_note(&smf, bar * 48, 0, 60, 100, 20);
        det_smf_note(&smf, bar * 48 + 24, 0, 64, 100, 24);
    }
    /* the loop goes back to the first note, past the tempo, which shares its tick */
    if (loop->repeats)
        det_smf_loop(&smf, 48, 0, loop->repeats);
    det_smf_end(&smf, bars * 48);
    S_MidiSong *song = det_smf_song(&smf, bank);
    S_MidiPlayer *player = S_MidiPlayerCreate(DET_RATE);
    CHECK(player && S_MidiPlayerStart(player, song, loop->restart) == MOTECH_OK);
    uint64_t hash = DET_SEED;
    render(player, &hash, 8000, 200);
    CHECK(S_MidiPlayerActive(player) == loop->restart);
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
    S_MidiBankFree(bank);
    return hash;
}

static void check_loop_boundaries(void) {
    const Loop marked = {.repeats = 2}, written = {.copies = 3}, shorter = {.copies = 2};
    const Loop again = {.repeats = 2, .restart = true};
    const uint64_t base = det_poisoned(play_bars, &marked);
    CHECK(det_poisoned(play_bars, &written) == base);
    CHECK(det_poisoned(play_bars, &shorter) != base);
    CHECK(det_poisoned(play_bars, &again) != base);
}

/** 64 held notes on the right and left ears, then one more: returns whether the left ear still
 * sounds. */
static bool left_survives(uint8_t quiet_velocity, bool one_more) {
    S_MidiBank *bank = det_bank();
    static DetSmf smf;
    det_smf_begin(&smf, 1);
    det_smf_track(&smf);
    det_smf_message(&smf, 0, 0xb0, 10, 127);
    det_smf_message(&smf, 0, 0xb1, 10, 0);
    for (uint8_t i = 0; i < 64; i++) {
        const uint8_t channel = i == 40 ? 1 : 0;
        det_smf_message(&smf, 0, (uint8_t)(0x90u | channel), (uint8_t)(30 + i),
                        i == 40 ? quiet_velocity : 100);
    }
    if (one_more)
        det_smf_message(&smf, 48, 0x90, 100, 100);
    det_smf_end(&smf, 960);
    S_MidiSong *song = det_smf_song(&smf, bank);
    S_MidiPlayer *player = S_MidiPlayerCreate(DET_RATE);
    CHECK(player && S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    static float mix[8000 * 2], send[8000];
    memset(mix, 0, sizeof mix);
    memset(send, 0, sizeof send);
    S_MidiRender(player, mix, send, 8000, 1.0f);
    bool left = false, right = false;
    for (size_t f = 7000; f < 8000; f++) {
        left = left || mix[f * 2] != 0.0f;
        right = right || mix[f * 2 + 1] != 0.0f;
    }
    CHECK(right);
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
    S_MidiBankFree(bank);
    return left;
}

static void check_note_stealing(void) {
    CHECK(left_survives(20, false));
    /* the 65th note takes the quietest voice, the lone one on the left, wherever it sits among the
     * others */
    CHECK(!left_survives(20, true));
    CHECK(left_survives(127, true));
}

int det_test_midi(void) {
    check_tune();
    check_loop_boundaries();
    check_note_stealing();
    return 0;
}
