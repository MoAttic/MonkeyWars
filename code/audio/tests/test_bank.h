/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A small music bank for the audio tests: the bank file the importer writes, and the samples it names.
 *
 * Instrument 0 plays sample 7, a sine of 32 frames a cycle that loops forever, with its root key at note 60: at the
 * cartridge synth's 22050 Hz, the rate each sample's WAV header carries, that is 689.0625 Hz. Instrument 1 plays sample
 * 8, a sine of 16 frames a cycle. The percussion set plays sample 9, a sine that does not loop and ends after 3200 frames.
 */
#ifndef AUDIO_TEST_BANK_H
#define AUDIO_TEST_BANK_H

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_midi.h"

constexpr uint32_t TEST_BANK_RATE = 22050;
constexpr size_t TEST_BANK_SAMPLE_FRAMES = 3200;
constexpr size_t TEST_BANK_HEAD_BYTES = 16;
constexpr size_t TEST_BANK_RECORD_BYTES = 48;
constexpr size_t TEST_BANK_FILE_BYTES = TEST_BANK_HEAD_BYTES + 3 * TEST_BANK_RECORD_BYTES;

/**
 * Writes a little endian word.
 *
 * @param p Four writable bytes.
 * @param v The word.
 */
static void bank_put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8u);
    p[2] = (uint8_t)(v >> 16u);
    p[3] = (uint8_t)(v >> 24u);
}

/**
 * Writes one sound record of the bank file.
 *
 * @param r The 48 byte record.
 * @param instrument The program or 0xffff for percussion.
 * @param sample The sample id.
 * @param key_min The lowest key.
 * @param key_max The highest key.
 * @param loops True to loop the whole sample forever.
 */
static void bank_record(uint8_t *r, uint32_t instrument, uint32_t sample, uint8_t key_min, uint8_t key_max, bool loops)
{
    memset(r, 0, TEST_BANK_RECORD_BYTES);
    r[44] = 127;
    r[45] = 64;
    r[46] = 200;
    bank_put32(r, instrument);
    bank_put32(r + 4, sample);
    r[9] = 127;
    r[10] = key_min;
    r[11] = key_max;
    r[12] = 60;
    r[14] = 64;
    r[15] = 127;
    bank_put32(r + 16, 2000);
    bank_put32(r + 20, 0xffffffffu);
    bank_put32(r + 24, 50000);
    r[28] = 127;
    r[29] = 127;
    if (loops) {
        bank_put32(r + 36, (uint32_t)TEST_BANK_SAMPLE_FRAMES);
        bank_put32(r + 40, 0xffffffffu);
    }
}

/**
 * Builds the bank file.
 *
 * @param out TEST_BANK_FILE_BYTES writable bytes.
 */
static void bank_file(uint8_t *out)
{
    static const uint8_t tag[4] = {'M', 'W', 'I', 'B'};
    memcpy(out, tag, sizeof tag);
    bank_put32(out + 4, 3);
    bank_put32(out + 8, 2);
    bank_put32(out + 12, 3);
    bank_record(out + TEST_BANK_HEAD_BYTES, 0, 7, 24, 96, true);
    bank_record(out + TEST_BANK_HEAD_BYTES + TEST_BANK_RECORD_BYTES, 1, 8, 0, 127, true);
    bank_record(out + TEST_BANK_HEAD_BYTES + 2 * TEST_BANK_RECORD_BYTES, 0xffff, 9, 35, 81, false);
}

/**
 * Loads a test sample: a sine whose period is 32 frames for sample 7, 16 for 8 and 32 for 9, at TEST_BANK_RATE.
 *
 * @param user Counts the loads, may be null.
 * @param id The sample id.
 * @param pcm Receives the samples.
 * @param frames Receives the count.
 * @param rate Receives TEST_BANK_RATE.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for an id the bank does not have.
 */
static int bank_load(void *user, uint32_t id, int16_t **pcm, size_t *frames, uint32_t *rate)
{
    if (id < 7 || id > 9)
        return MOTECH_ERR_NOT_FOUND;
    if (user)
        (*(int *)user)++;
    const double period = id == 8 ? 16.0 : 32.0;
    int16_t *data = malloc(TEST_BANK_SAMPLE_FRAMES * sizeof *data);
    if (!data)
        return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < TEST_BANK_SAMPLE_FRAMES; i++)
        data[i] = (int16_t)lrint(20000.0 * sin(6.283185307179586 * (double)i / period));
    *pcm = data;
    *frames = TEST_BANK_SAMPLE_FRAMES;
    *rate = TEST_BANK_RATE;
    return MOTECH_OK;
}

/**
 * Loads the test bank.
 *
 * @return The bank, never null.
 */
[[maybe_unused]] static S_MidiBank *bank_make(void)
{
    uint8_t file[TEST_BANK_FILE_BYTES];
    bank_file(file);
    S_MidiBank *bank = nullptr;
    if (S_MidiBankLoad(file, sizeof file, bank_load, nullptr, &bank) != MOTECH_OK)
        abort();
    return bank;
}

#endif
