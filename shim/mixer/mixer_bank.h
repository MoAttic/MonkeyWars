/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native mixer, bank side: every wave table of a loaded sound bank decoded to host-order 16-bit PCM once, at load, so
 * playback never decodes per frame. The input is the bank as the game loads it: the control container (the bytes
 * n64c_alctl.c walks, in ROM byte order) and the wave table image the containers' wave bases index. The decoder is
 * the codebook predictor (order 2) over 9-byte frames of 16 samples; the unit test compares it against frozen
 * vectors that the removed command-list interpreter produced. */
#ifndef MIXER_BANK_H
#define MIXER_BANK_H
#include <stddef.h>
#include <stdint.h>

/* How a wave of a lazy bank decodes itself: ready answers the wave's samples, decoding them the first time. The bank
 * that made the wave defines it, so a user of a wave needs nothing of the bank beyond the wave. */
typedef struct {
    const int16_t *(*ready)(const void *wave);
} MixerLazy;

typedef struct {
    uint32_t id;           /* byte offset of the wave record in the control container (n64c_al_ctl_waves .offset) */
    int16_t *pcm;          /* count host-order samples, decoded from the first sample of the wave */
    uint32_t count;
    uint32_t loopStart;    /* sample range of the loop, loopCount 0 = not looped, 0xFFFFFFFF = forever */
    uint32_t loopEnd;
    uint32_t loopCount;
    int16_t *loopPcm;      /* ADPCM only: loopEnd - loopStart samples decoded from the record's loop state, which is
                              what playback reads after each wrap; NULL unless the wave loops. A raw wave loops in pcm. */
    const MixerLazy *lazy; /* set on an ADPCM wave of a lazy bank (mixer_bank_load_lazy) whose samples are not decoded
                              yet: pcm and loopPcm are NULL until lazy->ready; NULL for every other wave */
#ifdef RAGE_NO_SDK_AUDIO
    int16_t (*read_sample)(uint32_t index);
#endif
} MixerWave;

typedef struct MixerBank MixerBank;

/* Decodes every wave table of the container. Returns NULL (nothing allocated) when the container is malformed, a wave
 * lies outside tbl, an ADPCM frame names a predictor the book lacks, a book is not order 2, or a loop leaves its wave. */
MixerBank *mixer_bank_load(const uint8_t *ctl, size_t ctlLen, const uint8_t *tbl, size_t tblLen);
/* The same bank, with each ADPCM wave decoded when it is first played (mixer_wave_ready) in place of at load. The bank
 * keeps its own copy of the containers, 9 bytes for every 16 samples, and a wave that is never played never takes the
 * 32 bytes the decoded samples would. Fails as mixer_bank_load does, except that a wave whose frames name a predictor
 * the book lacks is found when it is first played, not at load. */
MixerBank *mixer_bank_load_lazy(const uint8_t *ctl, size_t ctlLen, const uint8_t *tbl, size_t tblLen);
/* The wave's decoded samples, decoding them first when the wave is of a lazy bank and was not played before. NULL when
 * the wave has none or its decode fails. Called from the one thread that starts voices. */
const int16_t *mixer_wave_ready(const MixerWave *wave);
void mixer_bank_free(MixerBank *bank);
size_t mixer_bank_count(const MixerBank *bank);
/* The n-th wave, ascending by id; NULL when n is out of range. */
const MixerWave *mixer_bank_wave(const MixerBank *bank, size_t n);
/* The wave whose record sits at byte offset id of the container; NULL when there is none. */
const MixerWave *mixer_bank_find(const MixerBank *bank, uint32_t id);
/* The program tables of the same container (mixer_tree.h): banks, instruments, sounds, envelopes, key maps. Owned by
 * the bank and freed with it; mixer_bank_load fails when they do not decode. */
typedef struct MixerTree MixerTree;
const MixerTree *mixer_bank_tree(const MixerBank *bank);

/* The two decoders, exposed for the unit test and for loaders of other containers. Both return 0 on success. */
/* frames 9-byte frames at src to frames * 16 samples. book is npredictors * 16 host-order halfwords (order 2); state
 * is the 16 samples preceding the first frame (NULL = silence). Fails when a frame names a predictor >= npredictors. */
int mixer_adpcm_decode(const uint8_t *src, size_t frames, const int16_t *book, int npredictors, const int16_t *state,
                       int16_t *out);
/* bytes/2 big-endian halfwords at src to host order. */
void mixer_raw16_decode(const uint8_t *src, size_t samples, int16_t *out);
#endif
