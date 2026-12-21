/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The control container walker and the ADPCM decoder of the ROM importer. Frame layout: one byte (scale in the
 * high nibble, predictor in the low), then eight bytes of sixteen signed 4-bit residuals, high nibble first. Each
 * half frame of eight samples is the residual plus the book's two rows applied to the two previous output samples
 * plus the second row applied to the half frame's own earlier residuals, in 11-bit fixed point, saturated to 16
 * bits.
 */
#include "packaging/native/inst_audio.h"

#include <stdlib.h>

typedef struct {
    const uint8_t *c;
    uint32_t len;
    int bad;
} Rd;

enum { FLAG_MASK = 0x7FFFFF };

/**
 * Reads a big-endian word, marks the reader bad when it lies outside the container.
 * @param r The reader.
 * @param o Byte offset.
 * @return The word, 0 when bad.
 */
static uint32_t u32at(Rd *r, uint32_t o)
{
    if (o > r->len || r->len - o < 4) {
        r->bad = 1;
        return 0;
    }
    return (uint32_t)r->c[o] << 24 | (uint32_t)r->c[o + 1] << 16 | (uint32_t)r->c[o + 2] << 8 | r->c[o + 3];
}

/**
 * Reads a big-endian halfword, marks the reader bad when it lies outside the container.
 * @param r The reader.
 * @param o Byte offset.
 * @return The halfword, 0 when bad.
 */
static uint32_t u16at(Rd *r, uint32_t o)
{
    if (o > r->len || r->len - o < 2) {
        r->bad = 1;
        return 0;
    }
    return (uint32_t)r->c[o] << 8 | r->c[o + 1];
}

/**
 * Reads a byte, marks the reader bad when it lies outside the container.
 * @param r The reader.
 * @param o Byte offset.
 * @return The byte, 0 when bad.
 */
static uint32_t u8at(Rd *r, uint32_t o)
{
    if (o >= r->len) {
        r->bad = 1;
        return 0;
    }
    return r->c[o];
}

/**
 * Reads a signed big-endian word.
 * @param r The reader.
 * @param o Byte offset.
 * @return The value.
 */
static int32_t s32at(Rd *r, uint32_t o)
{
    return (int32_t)u32at(r, o);
}

/**
 * Reads a signed big-endian halfword.
 * @param r The reader.
 * @param o Byte offset.
 * @return The value.
 */
static int16_t s16at(Rd *r, uint32_t o)
{
    return (int16_t)u16at(r, o);
}

/**
 * Reads an offset field, which carries flag bits above the offset.
 * @param r The reader.
 * @param o Byte offset of the field.
 * @return The offset.
 */
static uint32_t offat(Rd *r, uint32_t o)
{
    return u32at(r, o) & FLAG_MASK;
}

/**
 * Finds the offset of one bank file of the container.
 * @param ctl The container.
 * @param len Its length.
 * @param n The file index.
 * @param file_offset Receives the file's offset, may be nullptr.
 * @return The file count, 0 when the container or the index is bad.
 */
static int32_t ctl_file(const uint8_t *ctl, int32_t len, int32_t n, uint32_t *file_offset)
{
    if (!ctl || len < 4) return 0;
    Rd r = {.c = ctl, .len = (uint32_t)len};
    const int32_t count = s32at(&r, 0);
    if (count <= 0 || count > 256 || n < 0 || n >= count) return 0;
    const uint32_t o = offat(&r, 4 + 8 * (uint32_t)n);
    if (r.bad || o >= (uint32_t)len) return 0;
    if (file_offset) *file_offset = o;
    return count;
}

typedef struct {
    Rd r;
    uint8_t *done;
    InstAlWave *out;
    int32_t max, n;
} Ww;

/**
 * Claims a record so that a shared record is visited once.
 * @param w The walk.
 * @param o The record offset.
 * @return 1 when the record is new, 0 when it was visited or the offset is bad.
 */
static int wfresh(Ww *w, uint32_t o)
{
    if (o >= w->r.len || (o & 3u)) {
        w->r.bad = 1;
        return 0;
    }
    if (w->done[o >> 2]) return 0;
    w->done[o >> 2] = 1;
    return 1;
}

/**
 * Records one wave.
 * @param w The walk.
 * @param o The wave record offset.
 */
static void walk_wave(Ww *w, uint32_t o)
{
    if (!o || !wfresh(w, o)) return;
    InstAlWave v = {.offset = o, .base = u32at(&w->r, o), .len = u32at(&w->r, o + 4),
                    .type = (uint8_t)u8at(&w->r, o + 8), .loop = offat(&w->r, o + 12)};
    if (v.type != INST_AL_ADPCM_WAVE && v.type != INST_AL_RAW16_WAVE) w->r.bad = 1;
    if (v.type == INST_AL_ADPCM_WAVE) v.book = offat(&w->r, o + 16);
    if (w->r.bad) return;
    if (w->out && w->n < w->max) w->out[w->n] = v;
    w->n++;
}

/**
 * Walks one sound record.
 * @param w The walk.
 * @param o The sound record offset.
 */
static void walk_sound(Ww *w, uint32_t o)
{
    if (!o || !wfresh(w, o)) return;
    walk_wave(w, offat(&w->r, o + 8));
}

/**
 * Walks one instrument record.
 * @param w The walk.
 * @param o The instrument record offset.
 */
static void walk_inst(Ww *w, uint32_t o)
{
    if (!o || !wfresh(w, o)) return;
    const int32_t n = s16at(&w->r, o + 14);
    if (n < 0 || n > 4096) {
        w->r.bad = 1;
        return;
    }
    for (int32_t i = 0; i < n && !w->r.bad; i++) walk_sound(w, offat(&w->r, o + 16 + 4 * (uint32_t)i));
}

/**
 * Walks one bank record.
 * @param w The walk.
 * @param o The bank record offset.
 */
static void walk_bank(Ww *w, uint32_t o)
{
    if (!o || !wfresh(w, o)) return;
    const int32_t n = s16at(&w->r, o);
    if (n < 0 || n > 4096) {
        w->r.bad = 1;
        return;
    }
    walk_inst(w, offat(&w->r, o + 8));
    for (int32_t i = 0; i < n && !w->r.bad; i++) walk_inst(w, offat(&w->r, o + 12 + 4 * (uint32_t)i));
}

int32_t inst_al_waves(const uint8_t *ctl, int32_t len, InstAlWave *out, int32_t max)
{
    const int32_t count = ctl_file(ctl, len, 0, nullptr);
    if (!count) return -1;
    Ww w = {.r = {.c = ctl, .len = (uint32_t)len}, .out = out, .max = max};
    w.done = calloc((size_t)len / 4 + 1, 1);
    if (!w.done) return -1;
    for (int32_t f = 0; f < count && !w.r.bad; f++) {
        uint32_t o = 0;
        ctl_file(ctl, len, f, &o);
        if (!wfresh(&w, o)) continue;
        const int32_t n = s16at(&w.r, o + 2);
        if (n < 0 || n > 256) {
            w.r.bad = 1;
            break;
        }
        for (int32_t i = 0; i < n && !w.r.bad; i++) walk_bank(&w, offat(&w.r, o + 4 + 4 * (uint32_t)i));
    }
    free(w.done);
    return w.r.bad ? -1 : w.n;
}

int inst_al_book(const uint8_t *ctl, int32_t len, uint32_t offset, int32_t *order, int32_t *npredictors, int16_t *out,
                 int32_t cap)
{
    if (!ctl || len < 0 || !offset || !order || !npredictors) return 0;
    Rd r = {.c = ctl, .len = (uint32_t)len};
    const int32_t o = s32at(&r, offset), np = s32at(&r, offset + 4);
    if (r.bad || o < 0 || np < 0 || o > 16 || np > 64) return 0;
    *order = o;
    *npredictors = np;
    if (!out) return 1;
    if (cap < o * np * 8) return 0;
    for (int32_t i = 0; i < o * np * 8; i++) out[i] = s16at(&r, offset + 8 + 2 * (uint32_t)i);
    return !r.bad;
}

/**
 * Saturates a value to 16 bits.
 * @param x The value.
 * @return The clamped sample.
 */
static int16_t sat(int32_t x)
{
    return (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
}

/**
 * Decodes one half frame of eight samples. The accumulator is 32-bit and wraps the same everywhere.
 * @param dst Receives eight samples.
 * @param res The sixteen residuals of the frame, already offset to this half.
 * @param row The first row of the predictor's book.
 * @param l1 The previous output sample.
 * @param l2 The output sample before it.
 */
static void half(int16_t *dst, const int16_t *res, const int16_t *row, int16_t l1, int16_t l2)
{
    const int16_t *row2 = row + 8;
    for (int i = 0; i < 8; i++) {
        uint32_t acc = (uint32_t)((int32_t)res[i] * 2048) + (uint32_t)((int32_t)row[i] * l1) +
                       (uint32_t)((int32_t)row2[i] * l2);
        for (int k = 0; k < i; k++) acc += (uint32_t)((int32_t)row2[k] * res[i - 1 - k]);
        dst[i] = sat((int32_t)acc >> 11);
    }
}

int inst_adpcm_decode(const uint8_t *src, size_t frames, const int16_t *book, int npredictors, const int16_t *state,
                      int16_t *out)
{
    int16_t last[16] = {0};
    if (state)
        for (int i = 0; i < 16; i++) last[i] = state[i];
    for (size_t f = 0; f < frames; f++, src += 9, out += 16) {
        const unsigned scale = src[0] >> 4, pred = src[0] & 15u;
        if ((int)pred >= npredictors) return -1;
        const unsigned shift = scale < 12 ? 12 - scale : 0;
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
