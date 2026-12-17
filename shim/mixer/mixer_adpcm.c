/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Order-2 codebook ADPCM and raw 16-bit decoding for the native mixer (mixer_bank.h). Frame layout: one byte (scale in
 * the high nibble, predictor in the low), then eight bytes of sixteen signed 4-bit residuals, high nibble first. Each
 * half frame of eight samples is residual + the book's two rows applied to the two previous output samples + the
 * second row applied to the half frame's own earlier residuals, in 11-bit fixed point, saturated to 16 bits. */
#include "mixer_bank.h"

static int16_t sat(int32_t x) { return (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x); }

/* Wrapping 32-bit arithmetic: the accumulator is 32-bit by definition, so an extreme book wraps the same everywhere. */
static void half(int16_t *dst, const int16_t *res, const int16_t *row, int16_t l1, int16_t l2)
{
    const int16_t *row2 = row + 8;
    for (int i = 0; i < 8; i++) {
        uint32_t acc = (uint32_t)((int32_t)res[i] * 2048) + (uint32_t)((int32_t)row[i] * l1) + (uint32_t)((int32_t)row2[i] * l2);
        for (int k = 0; k < i; k++) acc += (uint32_t)((int32_t)row2[k] * res[i - 1 - k]);
        dst[i] = sat((int32_t)acc >> 11);
    }
}

int mixer_adpcm_decode(const uint8_t *src, size_t frames, const int16_t *book, int npredictors, const int16_t *state,
                       int16_t *out)
{
    int16_t last[16] = {0};
    if (state) for (int i = 0; i < 16; i++) last[i] = state[i];
    for (size_t f = 0; f < frames; f++, src += 9, out += 16) {
        unsigned scale = src[0] >> 4, pred = src[0] & 15u;
        if ((int)pred >= npredictors) return -1;
        unsigned shift = scale < 12 ? 12 - scale : 0;
        int16_t res[16];
        for (int i = 0; i < 8; i++) {
            res[2 * i] = (int16_t)((int16_t)((unsigned)(src[1 + i] & 0xf0u) << 8) >> shift);
            res[2 * i + 1] = (int16_t)((int16_t)((unsigned)(src[1 + i] & 0x0fu) << 12) >> shift);
        }
        const int16_t *row = book + 16 * pred;
        half(last, res, row, last[14], last[15]);
        half(last + 8, res + 8, row, last[6], last[7]);
        for (int i = 0; i < 16; i++) out[i] = last[i];
    }
    return 0;
}

void mixer_raw16_decode(const uint8_t *src, size_t samples, int16_t *out)
{
    for (size_t i = 0; i < samples; i++) out[i] = (int16_t)(((unsigned)src[2 * i] << 8) | src[2 * i + 1]);
}
