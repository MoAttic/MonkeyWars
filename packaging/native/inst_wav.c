/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_wav.h"
#include "packaging/native/inst_audio.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define FRAME_BYTES INST_WAV_FRAME_BYTES
#define FRAME_SAMPLES INST_WAV_FRAME_SAMPLES
#define HEAD_BYTES 44u /* RIFF header, fmt chunk and the data chunk's head */
#define KEEP_ID "adpc"

static void put16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v) {
    put16(p, v);
    put16(p + 2, v >> 16);
}

static uint32_t get16(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8;
}

static uint32_t get32(const uint8_t *p) {
    return get16(p) | get16(p + 2) << 16;
}

int inst_wav_write(const uint8_t *adpcm, size_t frames, const int16_t *book, int np, uint8_t **out,
                   size_t *size) {
    const size_t samples = frames * FRAME_SAMPLES, data = samples * 2, keep = frames * FRAME_BYTES;
    const bool bad_order = np < 1 || np > 16;
    const bool too_long = data > 0x40000000u || keep > 0x40000000u;
    if (!frames || bad_order || too_long)
        return -1;
    int16_t *pcm = malloc(samples * sizeof *pcm);
    const size_t keep_padded = keep + (keep & 1), total = HEAD_BYTES + data + 8 + keep_padded;
    uint8_t *file = malloc(total);
    if (!pcm || !file || inst_adpcm_decode(adpcm, frames, book, np, NULL, pcm)) {
        free(pcm);
        free(file);
        return -1;
    }
    memcpy(file, "RIFF", 4);
    put32(file + 4, (uint32_t)(total - 8));
    memcpy(file + 8, "WAVEfmt ", 8);
    put32(file + 16, 16);
    put16(file + 20, 1); /* PCM */
    put16(file + 22, 1); /* mono */
    put32(file + 24, INST_WAV_RATE);
    put32(file + 28, INST_WAV_RATE * 2);
    put16(file + 32, 2);
    put16(file + 34, 16);
    memcpy(file + 36, "data", 4);
    put32(file + 40, (uint32_t)data);
    for (size_t i = 0; i < samples; i++)
        put16(file + HEAD_BYTES + 2 * i, (uint16_t)pcm[i]);
    uint8_t *tail = file + HEAD_BYTES + data;
    memcpy(tail, KEEP_ID, 4);
    put32(tail + 4, (uint32_t)keep);
    memcpy(tail + 8, adpcm, keep);
    if (keep & 1)
        tail[8 + keep] = 0;
    free(pcm);
    *out = file;
    *size = total;
    return 0;
}

/* ---- the encoder: the cheapest frame that the decoder turns back into the nearest samples ---- */

static int16_t sat(int32_t x) {
    if (x > 32767)
        return 32767;
    return (int16_t)(x < -32768 ? -32768 : x);
}

/* One half frame of eight samples, as the decoder makes them, choosing each residual nibble that
 * lands nearest the target. cur holds the samples so far, l1 and l2 the two before the half.
 * Returns the squared error. */
static uint64_t encode_half(int16_t *dst, uint8_t *nibble, const int16_t *row, int16_t l1,
                            int16_t l2, unsigned shift, const int16_t *target) {
    const int16_t *row2 = row + 8;
    int16_t res[8];
    uint64_t error = 0;
    for (int i = 0; i < 8; i++) {
        uint32_t base = (uint32_t)((int32_t)row[i] * l1) + (uint32_t)((int32_t)row2[i] * l2);
        for (int k = 0; k < i; k++)
            base += (uint32_t)((int32_t)row2[k] * res[i - 1 - k]);
        uint64_t best = UINT64_MAX;
        for (unsigned n = 0; n < 16; n++) {
            int16_t r = (int16_t)((int16_t)((n & 15u) << 12) >> shift);
            int16_t out = sat((int32_t)(base + (uint32_t)((int32_t)r * 2048)) >> 11);
            int64_t d = (int64_t)target[i] - out;
            uint64_t e = (uint64_t)(d * d);
            if (e < best) {
                best = e;
                nibble[i] = (uint8_t)n;
                res[i] = r;
                dst[i] = out;
            }
        }
        error += best;
    }
    return error;
}

/* One frame from the 16 samples the decoder holds before it. Tries each predictor and scale. */
static void encode_frame(uint8_t *out, int16_t last[16], const int16_t *book, int np,
                         const int16_t *target) {
    uint64_t best = UINT64_MAX;
    int16_t best_last[16] = {0};
    uint8_t best_nibble[16] = {0}, best_head = 0;
    for (int pred = 0; pred < np; pred++) {
        for (unsigned scale = 0; scale <= 12; scale++) {
            int16_t cur[16];
            uint8_t nibble[16];
            memcpy(cur, last, sizeof cur);
            const unsigned shift = scale < 12 ? 12 - scale : 0;
            const int16_t *row = book + 16 * pred;
            uint64_t e = encode_half(cur, nibble, row, cur[14], cur[15], shift, target);
            e += encode_half(cur + 8, nibble + 8, row, cur[6], cur[7], shift, target + 8);
            if (e < best) {
                best = e;
                memcpy(best_last, cur, sizeof cur);
                memcpy(best_nibble, nibble, sizeof nibble);
                best_head = (uint8_t)(scale << 4 | (unsigned)pred);
            }
        }
    }
    out[0] = best_head;
    for (int i = 0; i < 8; i++)
        out[1 + i] = (uint8_t)(best_nibble[2 * i] << 4 | best_nibble[2 * i + 1]);
    memcpy(last, best_last, sizeof best_last);
}

/* True for a request that can be served from a file with a RIFF WAVE head. */
static bool wav_readable(const uint8_t *wav, size_t size, size_t frames, int np) {
    const bool bad_frames = !frames || frames > SIZE_MAX / FRAME_SAMPLES;
    const bool bad_order = np < 1 || np > 16;
    if (bad_frames || bad_order || size < 12)
        return false;
    return memcmp(wav, "RIFF", 4) == 0 && memcmp(wav + 8, "WAVE", 4) == 0;
}

/* The chunks of a file that the reader uses. */
typedef struct {
    const uint8_t *data, *keep;
    size_t data_size, keep_size;
    bool fmt_ok;
} Chunks;

static Chunks find_chunks(const uint8_t *wav, size_t size) {
    Chunks found = {0};
    for (size_t at = 12; size - at >= 8;) {
        const uint8_t *chunk = wav + at + 8;
        size_t n = get32(wav + at + 4), room = size - at - 8;
        if (n > room)
            n = room; /* a writer that left the last length too large */
        const bool format = !memcmp(wav + at, "fmt ", 4) && n >= 16;
        if (format)
            found.fmt_ok = get16(chunk) == 1 && get16(chunk + 2) == 1 && get16(chunk + 14) == 16;
        else if (!memcmp(wav + at, "data", 4) && !found.data)
            found.data = chunk, found.data_size = n;
        else if (!memcmp(wav + at, KEEP_ID, 4) && !found.keep)
            found.keep = chunk, found.keep_size = n;
        at += 8 + n + (n & 1);
        if (at > size)
            break;
    }
    return found;
}

/* True when the kept frames still decode to exactly the samples of the file. */
static bool kept_gives(const uint8_t *keep, size_t frames, const int16_t *book, int np, const int16_t *pcm) {
    const size_t wanted = frames * FRAME_SAMPLES;
    int16_t *old = malloc(wanted * sizeof *old);
    const bool same = old && !inst_adpcm_decode(keep, frames, book, np, NULL, old) &&
                      !memcmp(old, pcm, wanted * sizeof *old);
    free(old);
    return same;
}

int inst_wav_read(const uint8_t *wav, size_t size, size_t frames, const int16_t *book, int np,
                  uint8_t *adpcm) {
    if (!wav_readable(wav, size, frames, np))
        return -1;
    const Chunks found = find_chunks(wav, size);
    const uint8_t *data = found.data, *keep = found.keep;
    if (!found.fmt_ok || !data || found.data_size < 2)
        return -1;
    const size_t wanted = frames * FRAME_SAMPLES, have = found.data_size / 2;
    int16_t *pcm = calloc(wanted, sizeof *pcm); /* silence past the end of a short file */
    if (!pcm)
        return -1;
    for (size_t i = 0; i < wanted && i < have; i++)
        pcm[i] = (int16_t)get16(data + 2 * i);
    bool same = false;
    if (keep && found.keep_size == frames * FRAME_BYTES && have == wanted)
        same = kept_gives(keep, frames, book, np, pcm);
    if (same) {
        memcpy(adpcm, keep, frames * FRAME_BYTES);
    } else {
        int16_t last[16] = {0};
        for (size_t f = 0; f < frames; f++)
            encode_frame(adpcm + f * FRAME_BYTES, last, book, np, pcm + f * FRAME_SAMPLES);
    }
    free(pcm);
    return 0;
}
