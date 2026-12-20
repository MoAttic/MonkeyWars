/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_WAV_H
#define INST_WAV_H
/* An N64 ADPCM sample as an editable PCM WAV file. The file is a standard mono 16 bit WAV of the
 * decoded sample, with the original ADPCM frames riding in a trailing chunk. Read back unchanged it
 * gives the original frames byte for byte. Edited, or saved by an editor that drops the chunk, it
 * is encoded again to the same number of frames, padded with silence or cut at the end to fit. */
#include <stddef.h>
#include <stdint.h>

enum {
    INST_WAV_RATE = 22050, /* the rate written in the file: the cartridge keeps none per sample */
    INST_WAV_FRAME_BYTES = 9, /* one ADPCM frame */
    INST_WAV_FRAME_SAMPLES = 16,
    /* the largest codebook: sixteen predictors of sixteen halfwords */
    INST_WAV_BOOK_HALVES = 256
};

/**
 * Writes the WAV of an ADPCM sample.
 *
 * @param adpcm The sample's frames.
 * @param frames How many frames.
 * @param book The codebook, np * 16 host order halfwords.
 * @param np The predictor count, 1 to 16.
 * @param out Receives the file, a malloc'd buffer the caller frees.
 * @param size Receives its length.
 * @return 0 on success, -1 for a frame naming a predictor outside the book or a failed allocation.
 */
int inst_wav_write(const uint8_t *adpcm, size_t frames, const int16_t *book, int np, uint8_t **out,
                   size_t *size);

/**
 * Reads a WAV back to the ADPCM frames of a sample of a given length.
 *
 * @param wav The file.
 * @param size Its length.
 * @param frames The sample's frame count, which the cartridge's tables fix.
 * @param book The codebook, np * 16 host order halfwords.
 * @param np The predictor count, 1 to 16.
 * @param adpcm Receives frames * 9 bytes.
 * @return 0 on success, -1 for a file that is not a mono 16 bit PCM WAV or has no samples.
 */
int inst_wav_read(const uint8_t *wav, size_t size, size_t frames, const int16_t *book, int np,
                  uint8_t *adpcm);
#endif
