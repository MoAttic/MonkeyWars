/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bank load for the native mixer (mixer_bank.h): the container facts come from mixer_ctl.c, the decoding from
 * mixer_adpcm.c. Everything is decoded here, once; the result is immutable until mixer_bank_free. */
#include "mixer_bank.h"
#include "mixer_ctl.h"
#include "mixer_tree.h"
#include <stdlib.h>
#include <string.h>

/* The source of one ADPCM wave of a lazy bank: the bank whose containers hold it and the wave's record. */
typedef struct {
    MixerLazy head; /* first, so a wave's lazy pointer is the LazyWave */
    const struct MixerBank *bank;
    N64cAlWave src;
} LazyWave;

static const int16_t *lazy_ready(const void *wave);

struct MixerBank {
    MixerWave *waves;
    size_t count;
    MixerTree *tree;
    /* A lazy bank keeps its own copy of the containers (one block, control then wave table) and the waves' sources. */
    uint8_t *owned;
    const uint8_t *ctl, *tbl;
    size_t ctlLen;
    LazyWave *lazy;
};

enum { FRAME_BYTES = 9, FRAME_SAMPLES = 16 };

static int by_id(const void *a, const void *b)
{
    uint32_t x = ((const N64cAlWave *)a)->offset, y = ((const N64cAlWave *)b)->offset;
    return x < y ? -1 : x > y;
}

static void free_waves(MixerWave *w, size_t n)
{
    for (size_t i = 0; i < n; i++) { free(w[i].pcm); free(w[i].loopPcm); }
    free(w);
}

static int load_adpcm(const uint8_t *ctl, size_t ctlLen, const uint8_t *tbl, const N64cAlWave *src, MixerWave *w)
{
    s32 order = 0, np = 0;
    if (!src->book || src->len % FRAME_BYTES) return -1;
    if (!n64c_al_ctl_book(ctl, (s32)ctlLen, src->book, &order, &np, NULL, 0) || order != 2 || np < 1) return -1;
    s16 *book = malloc((size_t)(order * np * 8) * sizeof *book);
    if (!book || !n64c_al_ctl_book(ctl, (s32)ctlLen, src->book, &order, &np, book, order * np * 8)) { free(book); return -1; }
    size_t frames = src->len / FRAME_BYTES;
    w->count = (uint32_t)(frames * FRAME_SAMPLES);
    w->pcm = malloc((frames ? frames : 1) * FRAME_SAMPLES * sizeof *w->pcm);
    int bad = !w->pcm || mixer_adpcm_decode(tbl + src->base, frames, book, np, NULL, w->pcm);
    if (!bad && src->loop) {
        N64cAlLoop lp;
        s16 state[16];
        bad = !n64c_al_ctl_loop(ctl, (s32)ctlLen, src->loop, &lp, state);
        if (!bad) {
            w->loopStart = lp.start; w->loopEnd = lp.end; w->loopCount = lp.count;
            if (lp.count) {
                /* The state is the sample frame before the loop's first frame; playback decodes from that frame on. */
                bad = lp.start >= lp.end || lp.end > w->count;
                size_t first = lp.start / FRAME_SAMPLES, last = ((size_t)lp.end + FRAME_SAMPLES - 1) / FRAME_SAMPLES;
                s16 *tmp = bad ? NULL : malloc((last - first) * FRAME_SAMPLES * sizeof *tmp);
                if (!bad && (!tmp || mixer_adpcm_decode(tbl + src->base + first * FRAME_BYTES, last - first, book, np, state, tmp))) bad = 1;
                if (!bad) {
                    w->loopPcm = malloc((size_t)(lp.end - lp.start) * sizeof *w->loopPcm);
                    if (!w->loopPcm) bad = 1;
                    else for (uint32_t i = 0; i < lp.end - lp.start; i++) w->loopPcm[i] = tmp[lp.start % FRAME_SAMPLES + i];
                }
                free(tmp);
            }
        }
    }
    free(book);
    return bad ? -1 : 0;
}

/* What load_adpcm checks and sets before any frame is decoded: the book, the length and the loop record. */
static int adpcm_header(const uint8_t *ctl, size_t ctlLen, const N64cAlWave *src, MixerWave *w)
{
    s32 order = 0, np = 0;
    if (!src->book || src->len % FRAME_BYTES) return -1;
    if (!n64c_al_ctl_book(ctl, (s32)ctlLen, src->book, &order, &np, NULL, 0) || order != 2 || np < 1) return -1;
    w->count = (uint32_t)((src->len / FRAME_BYTES) * FRAME_SAMPLES);
    if (src->loop) {
        N64cAlLoop lp;
        if (!n64c_al_ctl_loop(ctl, (s32)ctlLen, src->loop, &lp, NULL)) return -1;
        w->loopStart = lp.start; w->loopEnd = lp.end; w->loopCount = lp.count;
        if (lp.count && (lp.start >= lp.end || lp.end > w->count)) return -1;
    }
    return 0;
}

static int load_raw(const uint8_t *ctl, size_t ctlLen, const uint8_t *tbl, const N64cAlWave *src, MixerWave *w)
{
    if (src->len & 1) return -1;
    w->count = src->len / 2;
    w->pcm = malloc((w->count ? w->count : 1) * sizeof *w->pcm);
    if (!w->pcm) return -1;
    mixer_raw16_decode(tbl + src->base, w->count, w->pcm);
    if (src->loop) {
        N64cAlLoop lp;
        if (!n64c_al_ctl_loop(ctl, (s32)ctlLen, src->loop, &lp, NULL)) return -1;
        w->loopStart = lp.start; w->loopEnd = lp.end; w->loopCount = lp.count;
        if (lp.count && (lp.start >= lp.end || lp.end > w->count)) return -1;
    }
    return 0;
}

static void free_bank(MixerBank *b)
{
    free_waves(b->waves, b->count);
    mixer_tree_free(b->tree);
    free(b->lazy);
    free(b->owned);
    free(b);
}

static MixerBank *bank_load(const uint8_t *ctl, size_t ctlLen, const uint8_t *tbl, size_t tblLen, int lazy)
{
    if (!ctl || !tbl || ctlLen > 0x7FFFFFFFu) return NULL;
    s32 n = n64c_al_ctl_waves(ctl, (s32)ctlLen, NULL, 0);
    if (n < 0) return NULL;
    N64cAlWave *src = malloc(((size_t)n + 1) * sizeof *src);
    MixerBank *b = calloc(1, sizeof *b);
    if (b) b->waves = calloc((size_t)n + 1, sizeof *b->waves);
    if (!src || !b || !b->waves || n64c_al_ctl_waves(ctl, (s32)ctlLen, src, n) != n) goto fail;
    if (lazy) {
        /* The caller frees its containers once the bank is loaded: the bank keeps the bytes the waves decode from. */
        b->owned = malloc(ctlLen + tblLen);
        b->lazy = calloc((size_t)n + 1, sizeof *b->lazy);
        if (!b->owned || !b->lazy) goto fail;
        memcpy(b->owned, ctl, ctlLen);
        memcpy(b->owned + ctlLen, tbl, tblLen);
        b->ctl = b->owned;
        b->tbl = b->owned + ctlLen;
        b->ctlLen = ctlLen;
    }
    qsort(src, (size_t)n, sizeof *src, by_id);
    for (s32 i = 0; i < n; i++, b->count++) {
        MixerWave *w = &b->waves[i];
        w->id = src[i].offset;
        if (src[i].base > tblLen || src[i].len > tblLen - src[i].base) goto fail;
        if (lazy && src[i].type == N64C_AL_ADPCM_WAVE) {
            b->lazy[i] = (LazyWave){{lazy_ready}, b, src[i]};
            w->lazy = &b->lazy[i].head;
            if (adpcm_header(ctl, ctlLen, &src[i], w)) { b->count++; goto fail; }
            continue;
        }
        if ((src[i].type == N64C_AL_ADPCM_WAVE ? load_adpcm : load_raw)(ctl, ctlLen, tbl, &src[i], w)) { b->count++; goto fail; }
    }
    free(src);
    src = NULL;
    b->tree = mixer_tree_load(ctl, ctlLen, b);
    if (!b->tree) goto fail;
    return b;
fail:
    free(src);
    if (b) free_bank(b);
    return NULL;
}

MixerBank *mixer_bank_load(const uint8_t *ctl, size_t ctlLen, const uint8_t *tbl, size_t tblLen)
{
    return bank_load(ctl, ctlLen, tbl, tblLen, 0);
}

MixerBank *mixer_bank_load_lazy(const uint8_t *ctl, size_t ctlLen, const uint8_t *tbl, size_t tblLen)
{
    return bank_load(ctl, ctlLen, tbl, tblLen, 1);
}

const int16_t *mixer_wave_ready(const MixerWave *wave)
{
    if (!wave) return NULL;
    if (wave->pcm || !wave->lazy) return wave->pcm;
    return wave->lazy->ready(wave);
}

static const int16_t *lazy_ready(const void *given)
{
    const MixerWave *wave = given;
    if (wave->pcm) return wave->pcm;
    const LazyWave *lazy = (const LazyWave *)wave->lazy;
    MixerWave decoded = *wave;
    decoded.pcm = decoded.loopPcm = NULL;
    if (load_adpcm(lazy->bank->ctl, lazy->bank->ctlLen, lazy->bank->tbl, &lazy->src, &decoded)) {
        free(decoded.pcm);
        free(decoded.loopPcm);
        return NULL;
    }
    MixerWave *own = (MixerWave *)wave; /* the bank owns every wave it hands out */
    own->loopPcm = decoded.loopPcm;
    own->pcm = decoded.pcm;
    return own->pcm;
}

void mixer_bank_free(MixerBank *bank)
{
    if (!bank) return;
    free_bank(bank);
}
const MixerTree *mixer_bank_tree(const MixerBank *bank) { return bank ? bank->tree : NULL; }
size_t mixer_bank_count(const MixerBank *bank) { return bank ? bank->count : 0; }
const MixerWave *mixer_bank_wave(const MixerBank *bank, size_t n) { return bank && n < bank->count ? &bank->waves[n] : NULL; }
const MixerWave *mixer_bank_find(const MixerBank *bank, uint32_t id)
{
    size_t lo = 0, hi = bank ? bank->count : 0;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (bank->waves[mid].id == id) return &bank->waves[mid];
        if (bank->waves[mid].id < id) lo = mid + 1; else hi = mid;
    }
    return NULL;
}
