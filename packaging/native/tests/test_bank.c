/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The music bank of the audio container: the keymaps, root keys, envelopes and loops of each instrument pack into the
 * bank file the game's player reads, the container bank's unused sampleRate word never reaches it, and a bank the player
 * could not play is refused. */
#include "../../../tests/test_check.h"
#include "packaging/native/inst_audio.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    FILE_AT = 0x20,
    BANK_AT = 0x30,
    PERC_AT = 0x50,
    INST_AT = 0x70,
    SOUND_PERC = 0x90,
    SOUND_0 = 0xa0,
    ENV_AT = 0xb0,
    KEY_AT = 0xc0,
    KEY_PERC = 0xc8,
    WAVE_AT = 0xd0,
    WAVE_PERC = 0xe8,
    LOOP_AT = 0x100,
    CTL_BYTES = 0x120,
    SAMPLE_BASE = 0x4000
};

static void be16(uint8_t *p, unsigned v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

static void be32(uint8_t *p, uint32_t v) {
    be16(p, v >> 16);
    be16(p + 2, v & 0xffffu);
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* A container of one file holding one bank: a piano like instrument 0 with a looped sound, a percussion set with one
 * sound, and a missing instrument 1. */
static void make_ctl(uint8_t *ctl) {
    memset(ctl, 0, CTL_BYTES);
    be32(ctl, 1);
    be32(ctl + 4, FILE_AT);
    be16(ctl + FILE_AT + 2, 1);
    be32(ctl + FILE_AT + 4, BANK_AT);
    be16(ctl + BANK_AT, 2);
    be32(ctl + BANK_AT + 4, 44100); /* the sampleRate word the cartridge's synth never reads */
    be32(ctl + BANK_AT + 8, PERC_AT);
    be32(ctl + BANK_AT + 12, INST_AT);
    ctl[PERC_AT] = 127;
    ctl[PERC_AT + 1] = 64;
    ctl[INST_AT] = 110;
    ctl[INST_AT + 1] = 30;
    be16(ctl + INST_AT + 12, 400);
    be16(ctl + PERC_AT + 14, 1);
    be32(ctl + PERC_AT + 16, SOUND_PERC);
    be16(ctl + INST_AT + 14, 1);
    be32(ctl + INST_AT + 16, SOUND_0);
    be32(ctl + SOUND_0, ENV_AT);
    be32(ctl + SOUND_0 + 4, KEY_AT);
    be32(ctl + SOUND_0 + 8, WAVE_AT);
    ctl[SOUND_0 + 12] = 64;
    ctl[SOUND_0 + 13] = 100;
    be32(ctl + ENV_AT, 5000);
    be32(ctl + ENV_AT + 4, 300000);
    be32(ctl + ENV_AT + 8, 120000);
    ctl[ENV_AT + 12] = 127;
    ctl[ENV_AT + 13] = 90;
    ctl[KEY_AT] = 0;
    ctl[KEY_AT + 1] = 127;
    ctl[KEY_AT + 2] = 24;
    ctl[KEY_AT + 3] = 96;
    ctl[KEY_AT + 4] = 60;
    ctl[KEY_AT + 5] = (uint8_t)-12;
    be32(ctl + WAVE_AT, 0);
    be32(ctl + WAVE_AT + 4, 36); /* four frames, 64 samples */
    ctl[WAVE_AT + 8] = INST_AL_ADPCM_WAVE;
    be32(ctl + WAVE_AT + 12, LOOP_AT);
    be32(ctl + WAVE_AT + 16, 0x118);
    be32(ctl + LOOP_AT, 8);
    be32(ctl + LOOP_AT + 4, 40);
    be32(ctl + LOOP_AT + 8, 0xffffffffu);
    be32(ctl + SOUND_PERC, ENV_AT);
    be32(ctl + SOUND_PERC + 4, KEY_PERC);
    be32(ctl + SOUND_PERC + 8, WAVE_PERC);
    ctl[SOUND_PERC + 13] = 127;
    ctl[KEY_PERC + 1] = 127;
    ctl[KEY_PERC + 2] = 35;
    ctl[KEY_PERC + 3] = 81;
    ctl[KEY_PERC + 4] = 35;
    be32(ctl + WAVE_PERC, 36);
    be32(ctl + WAVE_PERC + 4, 18);
    ctl[WAVE_PERC + 8] = INST_AL_ADPCM_WAVE;
    be32(ctl + WAVE_PERC + 16, 0x118);
}

int main(void) {
    uint8_t ctl[CTL_BYTES];
    make_ctl(ctl);

    int32_t instruments = 0;
    InstAlSound sounds[4];
    Test_Check(inst_al_sounds(ctl, CTL_BYTES, 0, 0, &instruments, nullptr, 0) == 2, "two sounds count");
    Test_Check(inst_al_sounds(ctl, CTL_BYTES, 0, 0, &instruments, sounds, 4) == 2 && instruments == 2,
               "the bank lists its sounds and instrument count");
    Test_Check(sounds[0].instrument == INST_AL_PERCUSSION && sounds[0].key_min == 35 && sounds[0].key_max == 81 &&
                   sounds[0].wave_base == 36 && sounds[0].loop_count == 0,
               "the percussion set is listed first with its keymap");
    const InstAlSound *piano = &sounds[1];
    Test_Check(piano->instrument == 0 && piano->key_base == 60 && piano->detune == -12 && piano->key_min == 24 &&
                   piano->key_max == 96 && piano->vel_max == 127 && piano->volume == 100 && piano->pan == 64,
               "the sound keeps its root key, detune, key range and level");
    Test_Check(piano->attack_us == 5000 && piano->decay_us == 300000 && piano->release_us == 120000 &&
                   piano->attack_vol == 127 && piano->decay_vol == 90,
               "the sound keeps its envelope");
    Test_Check(piano->loop_start == 8 && piano->loop_end == 40 && piano->loop_count == 0xffffffffu,
               "the sound keeps its loop points");
    Test_Check(piano->instrument_volume == 110 && piano->instrument_pan == 30 && piano->bend_cents == 400 &&
                   sounds[0].bend_cents == 200,
               "the sound takes its instrument's volume, pan and bend range, 200 cents where none is named");
    Test_Check(inst_al_sounds(ctl, CTL_BYTES, 0, 1, &instruments, nullptr, 0) == -1, "a bank past the file is refused");
    Test_Check(inst_al_sounds(ctl, CTL_BYTES, 1, 0, &instruments, nullptr, 0) == -1, "a file past the container is refused");

    uint8_t *file = nullptr;
    size_t size = 0;
    Test_Check(!inst_al_bank_pack(ctl, CTL_BYTES, 0, 0, SAMPLE_BASE, &file, &size) && size == 16 + 2 * 48,
               "the bank packs to a header and two records");
    Test_Check(!memcmp(file, "MWIB", 4) && le32(file + 4) == 1 && le32(file + 8) == 2 &&
                   le32(file + 12) == 2,
               "the header names the version, instruments and sounds and no rate");
    const uint8_t *drum = file + 16, *note = file + 16 + 48;
    Test_Check(le32(drum) == INST_AL_PERCUSSION && le32(drum + 4) == SAMPLE_BASE + 36 && drum[10] == 35 && drum[11] == 81,
               "the percussion record names its sample by id and its keys");
    Test_Check(le32(note) == 0 && le32(note + 4) == SAMPLE_BASE && note[12] == 60 && (int8_t)note[13] == -12 &&
                   le32(note + 16) == 5000 && le32(note + 20) == 300000 && le32(note + 24) == 120000 && note[28] == 127 &&
                   note[29] == 90 && le32(note + 32) == 8 && le32(note + 36) == 40 && le32(note + 40) == 0xffffffffu,
               "the sound record carries the root key, envelope and loop");
    Test_Check(note[44] == 110 && note[45] == 30 && note[46] == (400 & 255) && note[47] == 400 >> 8,
               "the sound record carries the instrument's volume, pan and bend range");

    /* the container's sampleRate word does not reach the bank: 22050, 44100 or 0 pack to the same bytes */
    const size_t first_size = size;
    uint8_t first[16 + 2 * 48];
    memcpy(first, file, sizeof first);
    free(file);
    const uint32_t words[2] = {22050, 0};
    for (size_t i = 0; i < 2; i++) {
        make_ctl(ctl);
        be32(ctl + BANK_AT + 4, words[i]);
        file = nullptr;
        Test_Check(!inst_al_bank_pack(ctl, CTL_BYTES, 0, 0, SAMPLE_BASE, &file, &size) && size == first_size &&
                       !memcmp(file, first, sizeof first),
                   "the bank bytes do not depend on the container's sampleRate word");
        free(file);
    }

    /* a bank the player could not play is refused when it is written, never on the first note */
    make_ctl(ctl);
    ctl[WAVE_AT + 8] = INST_AL_RAW16_WAVE;
    Test_Check(inst_al_bank_pack(ctl, CTL_BYTES, 0, 0, SAMPLE_BASE, &file, &size) == -1, "a raw sample is refused");
    make_ctl(ctl);
    be32(ctl + LOOP_AT + 4, 65);
    Test_Check(inst_al_bank_pack(ctl, CTL_BYTES, 0, 0, SAMPLE_BASE, &file, &size) == -1, "a loop past its sample is refused");
    make_ctl(ctl);
    be32(ctl + SOUND_0 + 4, 0);
    Test_Check(inst_al_bank_pack(ctl, CTL_BYTES, 0, 0, SAMPLE_BASE, &file, &size) == -1, "a sound with no keymap is refused");
    make_ctl(ctl);
    Test_Check(inst_al_waves(ctl, CTL_BYTES, nullptr, 0) == 2, "the container lists its two waves");
    be32(ctl, 2);
    be32(ctl + 12, 0x1000);
    Test_Check(inst_al_waves(ctl, CTL_BYTES, nullptr, 0) == -1, "a second file outside the container is refused");
    puts("bank: ok");
    return 0;
}
