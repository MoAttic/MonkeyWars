/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The cartridge's audio container reader of the ROM importer.
 *
 * The importer reads the control container that names every sound of the cartridge and decodes its ADPCM
 * frames to PCM once, at import time. The running game never reads this container: it plays the WAV files the
 * importer wrote.
 */
#ifndef INST_AUDIO_H
#define INST_AUDIO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The kinds of sample a wave record can hold. */
enum { INST_AL_ADPCM_WAVE = 0, INST_AL_RAW16_WAVE = 1 };

/** One sample of the container. */
typedef struct {
    uint32_t offset;    /**< the wave record's own byte offset, its identity */
    uint32_t base, len; /**< the sample's bytes in the sample table image */
    uint32_t loop;      /**< byte offset of the loop record, 0 when absent */
    uint32_t book;      /**< byte offset of the ADPCM book, 0 when absent */
    uint8_t type;       /**< INST_AL_ADPCM_WAVE or INST_AL_RAW16_WAVE */
} InstAlWave;

/**
 * Lists the samples of a control container, each once.
 * @param ctl The container.
 * @param len Its length in bytes.
 * @param out Receives up to max samples, may be nullptr to only count.
 * @param max Capacity of out.
 * @return The number of distinct samples, -1 when the container is malformed.
 */
int32_t inst_al_waves(const uint8_t *ctl, int32_t len, InstAlWave *out, int32_t max);

/**
 * Reads an ADPCM book in host order.
 * @param ctl The container.
 * @param len Its length in bytes.
 * @param offset Byte offset of the book record.
 * @param order Receives the book order.
 * @param npredictors Receives the predictor count.
 * @param out Receives order * npredictors * 8 halfwords, may be nullptr.
 * @param cap Capacity of out in halfwords.
 * @return 1 on success, 0 when the record is malformed or cap is too small.
 */
int inst_al_book(const uint8_t *ctl, int32_t len, uint32_t offset, int32_t *order, int32_t *npredictors, int16_t *out,
                 int32_t cap);

/**
 * Decodes order 2 codebook ADPCM frames to PCM.
 * @param src The 9 byte frames.
 * @param frames How many frames.
 * @param book The codebook, npredictors * 16 host order halfwords.
 * @param npredictors The predictor count.
 * @param state The 16 samples before the first frame, nullptr for silence.
 * @param out Receives frames * 16 samples.
 * @return 0 on success, -1 when a frame names a predictor that the book lacks.
 */
int inst_adpcm_decode(const uint8_t *src, size_t frames, const int16_t *book, int npredictors, const int16_t *state,
                      int16_t *out);

#ifdef __cplusplus
}
#endif

#endif
