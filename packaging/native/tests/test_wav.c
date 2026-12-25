/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../../tests/test_check.h"
#include "packaging/native/inst_audio.h"
#include "packaging/native/inst_wav.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FRAMES = 40, NP = 2, HEAD = 44 };

/* Predictor 0 predicts nothing, predictor 1 carries half of the previous sample. */
static void make_book(int16_t *book) {
    memset(book, 0, 16 * NP * sizeof *book);
    for (int i = 0; i < 8; i++)
        book[16 + i] = 1024;
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void set32(uint8_t *p, uint32_t v) {
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

/* The frames of a sample the way a cartridge could hold them: any scale, both predictors, any
 * residual. */
static void make_frames(uint8_t *frames, unsigned seed) {
    for (size_t f = 0; f < FRAMES; f++) {
        uint8_t *p = frames + f * INST_WAV_FRAME_BYTES;
        seed = seed * 1664525u + 1013904223u;
        p[0] = (uint8_t)((seed >> 24) % 13 << 4 | (seed >> 16 & 1u));
        for (int i = 1; i < INST_WAV_FRAME_BYTES; i++) {
            seed = seed * 1664525u + 1013904223u;
            p[i] = (uint8_t)(seed >> 24);
        }
    }
}

/* The file an editor that drops unknown chunks would save: the header and the samples, with new
 * sample values. */
static size_t edited_file(const uint8_t *wav, const int16_t *pcm, size_t samples, uint8_t *out) {
    memcpy(out, wav, HEAD);
    for (size_t i = 0; i < samples; i++) {
        out[HEAD + 2 * i] = (uint8_t)pcm[i];
        out[HEAD + 2 * i + 1] = (uint8_t)((uint16_t)pcm[i] >> 8);
    }
    set32(out + 4, (uint32_t)(HEAD - 8 + 2 * samples));
    set32(out + 40, (uint32_t)(2 * samples));
    return HEAD + 2 * samples;
}

int main(void) {
    int16_t book[16 * NP];
    uint8_t frames[FRAMES * INST_WAV_FRAME_BYTES], back[FRAMES * INST_WAV_FRAME_BYTES];
    make_book(book);
    for (unsigned seed = 1; seed <= 20; seed++) {
        make_frames(frames, seed);
        uint8_t *wav;
        size_t size;
        Test_Check(!inst_wav_write(frames, FRAMES, book, NP, &wav, &size), "write the wav");
        Test_Check(!memcmp(wav, "RIFF", 4) && !memcmp(wav + 8, "WAVEfmt ", 8) &&
                       !memcmp(wav + 36, "data", 4),
                   "a standard RIFF wav");
        Test_Check(wav[20] == 1 && wav[22] == 1 && wav[34] == 16, "PCM, mono, 16 bit");
        Test_Check(le32(wav + 40) == FRAMES * INST_WAV_FRAME_SAMPLES * 2,
                   "the data chunk holds the decoded samples");
        Test_Check(le32(wav + 4) == size - 8, "the RIFF length is the file's");
        memset(back, 0xee, sizeof back);
        Test_Check(!inst_wav_read(wav, size, FRAMES, book, NP, back), "read the wav back");
        Test_Check(!memcmp(frames, back, sizeof frames),
                   "an unchanged wav gives the original frames byte for byte");
        free(wav);
    }

    /* an edited wav, or one an editor stripped of the chunk, is encoded again and decodes near what
     * was drawn */
    make_frames(frames, 7);
    uint8_t *wav, *edit = malloc(HEAD + 2 * FRAMES * INST_WAV_FRAME_SAMPLES);
    size_t size;
    Test_Check(!inst_wav_write(frames, FRAMES, book, NP, &wav, &size) && edit,
               "write the wav to edit");
    const size_t samples = FRAMES * INST_WAV_FRAME_SAMPLES;
    int16_t pcm[FRAMES * INST_WAV_FRAME_SAMPLES], decoded[FRAMES * INST_WAV_FRAME_SAMPLES];
    for (size_t i = 0; i < samples; i++)
        pcm[i] = (int16_t)(3000.0 * sin((double)i * 0.05));
    size_t edit_size = edited_file(wav, pcm, samples, edit);
    Test_Check(!inst_wav_read(edit, edit_size, FRAMES, book, NP, back), "read an edited wav");
    Test_Check(memcmp(frames, back, sizeof frames), "the edit changed the frames");
    Test_Check(!inst_adpcm_decode(back, FRAMES, book, NP, nullptr, decoded),
               "the encoded frames decode");
    int worst = 0;
    for (size_t i = 0; i < samples; i++) {
        int d = abs(decoded[i] - pcm[i]);
        worst = d > worst ? d : worst;
    }
    Test_Check(worst < 1024, "the encoded frames decode near the edited samples");

    /* a shorter wav is padded with silence, a longer one is cut at the sample's length */
    edit_size = edited_file(wav, pcm, samples / 2, edit);
    Test_Check(!inst_wav_read(edit, edit_size, FRAMES, book, NP, back) &&
                   !inst_adpcm_decode(back, FRAMES, book, NP, nullptr, decoded),
               "read a short wav");
    for (size_t i = samples / 2; i < samples; i++)
        Test_Check(decoded[i] == 0, "the missing end is silence");
    uint8_t longer[2 * sizeof frames];
    Test_Check(!inst_wav_read(wav, size, FRAMES / 2, book, NP, back),
               "read a wav for a shorter sample");
    Test_Check(!inst_wav_read(edit, edit_size, FRAMES * 2, book, NP, longer),
               "the length of the sample is the cartridge's, whatever the file holds");

    /* a file that is not a mono 16 bit PCM wav is refused */
    uint8_t bad[HEAD + 4];
    memcpy(bad, wav, sizeof bad);
    bad[22] = 2;
    Test_Check(inst_wav_read(bad, sizeof bad, FRAMES, book, NP, back) != 0,
               "a stereo wav is refused");
    memcpy(bad, wav, sizeof bad);
    bad[0] = 'X';
    Test_Check(inst_wav_read(bad, sizeof bad, FRAMES, book, NP, back) != 0,
               "a file that is no RIFF is refused");
    Test_Check(inst_wav_read(wav, 20, FRAMES, book, NP, back) != 0, "a cut off file is refused");
    Test_Check(inst_wav_read(wav, size, SIZE_MAX / INST_WAV_FRAME_SAMPLES + 1, book, NP, back) != 0,
               "a frame count whose samples overflow is refused");
    free(wav);
    free(edit);
    puts("wav: ok");
    return 0;
}
