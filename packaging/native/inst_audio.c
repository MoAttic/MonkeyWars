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
    const bool count_ok = count > 0 && count <= 256;
    if (!count_ok || n < 0 || n >= count) return 0;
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
        if (!ctl_file(ctl, len, f, &o)) {
            w.r.bad = 1; /* a file outside the container, never read offset 0 in its place */
            break;
        }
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

/**
 * Reads one sound record, with its envelope, key map, wave and loop.
 * @param r The reader.
 * @param o The sound record offset.
 * @param instrument The program number the sound belongs to.
 * @return The sound, the reader marked bad when a record lies outside the container or is missing.
 */
static InstAlSound read_sound(Rd *r, uint32_t o, uint32_t instrument)
{
    InstAlSound s = {.instrument = instrument};
    if (!o) {
        r->bad = 1;
        return s;
    }
    const uint32_t env = offat(r, o), key = offat(r, o + 4), wave = offat(r, o + 8);
    if (!env || !key || !wave) {
        r->bad = 1;
        return s;
    }
    s.pan = (uint8_t)u8at(r, o + 12);
    s.volume = (uint8_t)u8at(r, o + 13);
    s.attack_us = u32at(r, env);
    s.decay_us = u32at(r, env + 4);
    s.release_us = u32at(r, env + 8);
    s.attack_vol = (uint8_t)u8at(r, env + 12);
    s.decay_vol = (uint8_t)u8at(r, env + 13);
    s.vel_min = (uint8_t)u8at(r, key);
    s.vel_max = (uint8_t)u8at(r, key + 1);
    s.key_min = (uint8_t)u8at(r, key + 2);
    s.key_max = (uint8_t)u8at(r, key + 3);
    s.key_base = (uint8_t)u8at(r, key + 4);
    s.detune = (int8_t)u8at(r, key + 5);
    s.wave_base = u32at(r, wave);
    s.wave_len = u32at(r, wave + 4);
    s.wave_type = (uint8_t)u8at(r, wave + 8);
    const uint32_t loop = offat(r, wave + 12);
    if (loop) {
        s.loop_start = u32at(r, loop);
        s.loop_end = u32at(r, loop + 4);
        s.loop_count = u32at(r, loop + 8);
    }
    return s;
}

/**
 * Gives the place in a bank record that holds an instrument's offset.
 * @param bo The bank record offset.
 * @param i The instrument, -1 for the percussion set.
 * @return The offset of the slot.
 */
static uint32_t instrument_slot(uint32_t bo, int32_t i)
{
    return i < 0 ? bo + 8 : bo + 12 + 4 * (uint32_t)i;
}

/**
 * Reads the sounds of one instrument.
 * @param r The reader, marked bad on a bad record.
 * @param io The instrument record offset.
 * @param instrument The program number of the instrument.
 * @param out Receives the sounds, may be nullptr.
 * @param max Its room.
 * @param count The number of sounds seen so far, which grows.
 */
static void instrument_sounds(Rd *r, uint32_t io, uint32_t instrument, InstAlSound *out, int32_t max, int32_t *count)
{
    const int32_t sounds = s16at(r, io + 14);
    if (sounds < 0 || sounds > 4096) {
        r->bad = 1;
        return;
    }
    for (int32_t k = 0; k < sounds && !r->bad; k++) {
        InstAlSound s = read_sound(r, offat(r, io + 16 + 4 * (uint32_t)k), instrument);
        const int32_t bend = s16at(r, io + 12);
        s.instrument_volume = (uint8_t)u8at(r, io);
        s.instrument_pan = (uint8_t)u8at(r, io + 1);
        s.bend_cents = (uint16_t)(bend > 0 ? bend : 200);
        if (r->bad) break;
        if (out && *count < max) out[*count] = s;
        (*count)++;
    }
}

int32_t inst_al_sounds(const uint8_t *ctl, int32_t len, int32_t file, int32_t bank, int32_t *instruments, InstAlSound *out,
                       int32_t max)
{
    uint32_t fo = 0;
    if (!ctl_file(ctl, len, file, &fo) || !instruments) return -1;
    Rd r = {.c = ctl, .len = (uint32_t)len};
    const int32_t banks = s16at(&r, fo + 2);
    if (r.bad || bank < 0 || bank >= banks) return -1;
    const uint32_t bo = offat(&r, fo + 4 + 4 * (uint32_t)bank);
    /* the bank's sampleRate word at bo + 4 is not read: the cartridge's synth never reads it either */
    const int32_t n = s16at(&r, bo);
    const bool n_ok = n >= 0 && n <= 4096;
    if (r.bad || !bo || !n_ok) return -1;
    *instruments = n;
    int32_t count = 0;
    /* the percussion set comes first in the container, then each instrument */
    for (int32_t i = -1; i < n && !r.bad; i++) {
        const uint32_t io = offat(&r, instrument_slot(bo, i));
        if (!io) continue;
        instrument_sounds(&r, io, i < 0 ? INST_AL_PERCUSSION : (uint32_t)i, out, max, &count);
    }
    return r.bad ? -1 : count;
}

/**
 * Writes a little endian word.
 * @param p Four writable bytes.
 * @param v The word.
 */
static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

enum { BANK_HEAD = 16, BANK_RECORD = 48, BANK_VERSION = 1 };

/**
 * Tells whether a sound fits a record of the packed bank.
 * @param s The sound.
 * @return True when every field is in range.
 */
static bool bank_sound_ok(const InstAlSound *s)
{
    const uint32_t frames = s->wave_len / 9u * 16u;
    const bool wave_ok = s->wave_type == INST_AL_ADPCM_WAVE && s->wave_len && !(s->wave_len % 9u);
    const bool ranges_ok = s->key_min <= s->key_max && s->vel_min <= s->vel_max;
    const bool key_ok = s->key_base <= 127 && s->attack_vol <= 127 && s->decay_vol <= 127;
    const bool level_ok = s->volume <= 127 && s->pan <= 127 && s->instrument_volume <= 127;
    const bool loop_outside = s->loop_start >= s->loop_end || s->loop_end > frames;
    if (!wave_ok || !ranges_ok || !key_ok) return false;
    if (!level_ok || s->instrument_pan > 127) return false;
    return !s->loop_count || !loop_outside;
}

/**
 * Writes one record of the packed bank.
 * @param s The sound.
 * @param sample_base The offset of the sample data.
 * @param r BANK_RECORD writable bytes.
 */
static void put_bank_record(const InstAlSound *s, uint32_t sample_base, uint8_t *r)
{
    put_le32(r, s->instrument);
    put_le32(r + 4, sample_base + s->wave_base);
    r[8] = s->vel_min;
    r[9] = s->vel_max;
    r[10] = s->key_min;
    r[11] = s->key_max;
    r[12] = s->key_base;
    r[13] = (uint8_t)s->detune;
    r[14] = s->pan;
    r[15] = s->volume;
    put_le32(r + 16, s->attack_us);
    put_le32(r + 20, s->decay_us);
    put_le32(r + 24, s->release_us);
    r[28] = s->attack_vol;
    r[29] = s->decay_vol;
    put_le32(r + 32, s->loop_start);
    put_le32(r + 36, s->loop_end);
    put_le32(r + 40, s->loop_count);
    r[44] = s->instrument_volume;
    r[45] = s->instrument_pan;
    r[46] = (uint8_t)s->bend_cents;
    r[47] = (uint8_t)(s->bend_cents >> 8);
}

int inst_al_bank_pack(const uint8_t *ctl, int32_t len, int32_t file, int32_t bank, uint32_t sample_base, uint8_t **out,
                      size_t *size)
{
    int32_t instruments = 0;
    if (!out || !size) return -1;
    const int32_t n = inst_al_sounds(ctl, len, file, bank, &instruments, nullptr, 0);
    if (n <= 0) return -1;
    InstAlSound *sounds = calloc((size_t)n, sizeof *sounds);
    uint8_t *bytes = calloc(1, BANK_HEAD + (size_t)n * BANK_RECORD);
    if (!sounds || !bytes || inst_al_sounds(ctl, len, file, bank, &instruments, sounds, n) != n) goto fail;
    bytes[0] = 'M';
    bytes[1] = 'W';
    bytes[2] = 'I';
    bytes[3] = 'B';
    put_le32(bytes + 4, BANK_VERSION);
    put_le32(bytes + 8, (uint32_t)instruments);
    put_le32(bytes + 12, (uint32_t)n);
    for (int32_t i = 0; i < n; i++) {
        const InstAlSound *s = &sounds[i];
        if (!bank_sound_ok(s)) goto fail;
        put_bank_record(s, sample_base, bytes + BANK_HEAD + (size_t)i * BANK_RECORD);
    }
    free(sounds);
    *out = bytes;
    *size = BANK_HEAD + (size_t)n * BANK_RECORD;
    return 0;
fail:
    free(sounds);
    free(bytes);
    return -1;
}

int inst_al_book(const uint8_t *ctl, int32_t len, uint32_t offset, int32_t *order, int32_t *npredictors, int16_t *out,
                 int32_t cap)
{
    const bool source_ok = ctl && len >= 0 && offset;
    if (!source_ok || !order || !npredictors) return 0;
    Rd r = {.c = ctl, .len = (uint32_t)len};
    const int32_t o = s32at(&r, offset), np = s32at(&r, offset + 4);
    const bool order_ok = o >= 0 && o <= 16;
    const bool predictors_ok = np >= 0 && np <= 64;
    if (r.bad || !order_ok || !predictors_ok) return 0;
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
    if (x > 32767)
        return 32767;
    return (int16_t)(x < -32768 ? -32768 : x);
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
