/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The determinism matrix: one session of sounds, music and echo, issued by game ticks of
 * 37, 60, 144 and 984 Hz and pulled in several buffer sizes.
 */
#include "audio/tests/test_mixer.h"
#include "det.h"
#include "motech/status.h"

typedef struct Cell {
    uint32_t rate, hz;
    size_t block;
    float gain;
    uint8_t key;
} Cell;

static S_MidiSong *tune(const S_MidiBank *bank, uint8_t key) {
    static DetSmf smf;
    det_smf_begin(&smf, 1);
    det_smf_track(&smf);
    det_smf_tempo(&smf, 0, 60000);
    for (uint32_t i = 0; i < 8; i++)
        det_smf_note(&smf, i * 24, (uint8_t)(i % 3), (uint8_t)(key + i), 100, 20);
    det_smf_end(&smf, 192);
    return det_smf_song(&smf, bank);
}

/** A quarter of a second. What is asked for at a time in milliseconds is posted by the first tick
 * that reaches it. */
static uint64_t session(const void *arg) {
    const Cell *cell = arg;
    static DetSound sounds[8];
    for (size_t i = 0; i < 8; i++)
        det_sound(&sounds[i], (uint32_t)i + 40u, 1u + (uint32_t)(i & 1u), 32000);
    S_MidiBank *bank = det_bank();
    const MoTechCvar volume = det_cvar(0.8f), music = det_cvar(0.5f);
    S_Mixer *m = test_mixer(cell->rate, &volume, &music);
    CHECK(m && S_MixerSetEffect(m, 0.4f) == MOTECH_OK);
    CHECK(S_MixerMusicPlay(m, tune(bank, cell->key), 0.9f, true, 0) == MOTECH_OK);
    int ids[8] = {0};
    uint32_t due = 0;
    uint64_t hash = DET_SEED;
    for (uint64_t tick = 0; tick * 1000 < 250u * (uint64_t)cell->hz; tick++) {
        const uint64_t ms = tick * 1000 / cell->hz;
        for (; due <= ms && due <= 200; due += 10) {
            const uint32_t step = due / 10;
            if (step < 8) {
                const MoTechPlayDesc desc = {
                    .pcm = &sounds[step].pcm, .gain = cell->gain, .loop = (step & 1u) != 0};
                ids[step] = S_MixerPlay(m, &desc);
                CHECK(ids[step] > 0);
            } else if (step == 10) {
                CHECK(S_MixerSetPan(m, ids[1], -0.6f) == MOTECH_OK);
                CHECK(S_MixerSetPitch(m, ids[3], 1.5f) == MOTECH_OK);
                CHECK(S_MixerMusicFade(m, 0.3f, 40) == MOTECH_OK);
            } else if (step == 13) {
                CHECK(S_MixerRelease(m, ids[1], 0) == MOTECH_OK);
                CHECK(S_MixerMusicPlay(m, tune(bank, (uint8_t)(cell->key + 7)), 0.8f, true, 30) ==
                      MOTECH_OK);
            } else if (step == 17) {
                CHECK(S_MixerStop(m, ids[3]) == MOTECH_OK);
                CHECK(S_MixerSetEffect(m, 1.0f) == MOTECH_OK);
            } else if (step == 20) {
                CHECK(S_MixerMusicStop(m) == MOTECH_OK);
            }
        }
        const size_t frames =
            (size_t)((tick + 1) * cell->rate / cell->hz - tick * cell->rate / cell->hz);
        (void)det_render(m, &hash, frames, cell->block);
    }
    S_MixerDestroy(m);
    S_MidiBankFree(bank);
    return hash;
}

int det_test_matrix(uint32_t rate) {
    static const uint32_t cadences[] = {37, 60, 144, 984};
    static const size_t blocks[] = {64, 511, 2048};
    uint64_t seen[4];
    for (size_t c = 0; c < 4; c++) {
        Cell cell = {.rate = rate, .hz = cadences[c], .block = blocks[0], .gain = 0.7f, .key = 55};
        seen[c] = det_poisoned(session, &cell);
        for (size_t b = 1; b < 3; b++) {
            cell.block = blocks[b];
            CHECK(det_poisoned(session, &cell) == seen[c]);
        }
        for (size_t k = 0; k < c; k++)
            CHECK(seen[c] != seen[k]);
    }
    Cell other = {.rate = rate, .hz = 60, .block = 64, .gain = 0.6f, .key = 55};
    CHECK(det_poisoned(session, &other) != seen[1]);
    other.gain = 0.7f;
    other.key = 56;
    CHECK(det_poisoned(session, &other) != seen[1]);
    return 0;
}
