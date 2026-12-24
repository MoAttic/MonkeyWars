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

/** The instrument number of a bank's percussion set. */
enum { INST_AL_PERCUSSION = 0xffff };

/** One sound of an instrument, flattened from the container's linked records. */
typedef struct {
    uint32_t instrument;                              /**< the program number, or INST_AL_PERCUSSION */
    uint32_t wave_base, wave_len;                     /**< the sample's bytes in the sample table image */
    uint8_t wave_type;                                /**< INST_AL_ADPCM_WAVE or INST_AL_RAW16_WAVE */
    uint8_t vel_min, vel_max, key_min, key_max;       /**< the velocities and keys the sound answers */
    uint8_t key_base;                                 /**< the root key, the key the sample plays at its own pitch */
    int8_t detune;                                    /**< cents */
    uint8_t pan, volume;                              /**< the sound's pan and volume */
    uint32_t attack_us, decay_us, release_us;         /**< envelope times in microseconds */
    uint8_t attack_vol, decay_vol;                    /**< envelope levels, 0 to 127 */
    uint32_t loop_start, loop_end, loop_count;        /**< loop in samples, a count of 0 for no loop */
    uint8_t instrument_volume, instrument_pan;        /**< the volume and pan of the instrument the sound belongs to */
    uint16_t bend_cents;                              /**< what a full pitch bend adds, 200 where the bank names none */
} InstAlSound;

/**
 * Lists every sound of one bank of the container.
 * @param ctl The container.
 * @param len Its length in bytes.
 * @param file The bank file index.
 * @param bank The bank index in the file.
 * @param instruments Receives the bank's instrument count.
 * @param out Receives up to max sounds, may be nullptr to only count.
 * @param max Capacity of out.
 * @return The number of sounds, -1 when the container or the indices are malformed.
 */
int32_t inst_al_sounds(const uint8_t *ctl, int32_t len, int32_t file, int32_t bank, int32_t *instruments, InstAlSound *out,
                       int32_t max);

/**
 * Packs a bank into the music bank file of the pack: a "MWIB" version 3 header (magic, version, instrument count, sound
 * count) and one fixed record for each sound, little endian, which the game's player reads. Every sound must name an
 * ADPCM sample, which the importer writes as a WAV file named by the sample's id (sample_base plus its offset in the
 * sample table) at INST_WAV_RATE, the cartridge synth's output rate that every sample plays at for its root key. The
 * bank's own sampleRate word is not carried: the cartridge's synth never reads it.
 * @param ctl The container.
 * @param len Its length in bytes.
 * @param file The bank file index.
 * @param bank The bank index in the file.
 * @param sample_base The sample table's offset in the audio slice, which turns a sample offset into its id.
 * @param out Receives the file, a malloc'd buffer the caller frees.
 * @param size Receives its length.
 * @return 0 on success, -1 for a malformed bank, a sound with no ADPCM sample, a loop outside its sample, or no memory.
 */
int inst_al_bank_pack(const uint8_t *ctl, int32_t len, int32_t file, int32_t bank, uint32_t sample_base, uint8_t **out,
                      size_t *size);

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
