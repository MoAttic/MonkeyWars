/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Compare a synthetic bank with vectors frozen from the removed RSP interpreter. */
#include "../mixer/mixer_bank.h"
#include "../mixer/mixer_ctl.h"
#ifdef RAGE_NATIVE_RELEASE_AUDIO
#include "../mixer/release_audio_bank.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

#include "data/mixer_adpcm_vectors.inc"

static int same(const int16_t *a, const int16_t *b, size_t n, const char *what, uint32_t id)
{
    for (size_t i = 0; i < n; i++)
        if (a[i] != b[i]) { printf("FAIL %s id %x sample %zu: mixer %d reference %d\n", what, id, i, a[i], b[i]); return 0; }
    return 1;
}

/* ---- a hand-built bank: raw table, ADPCM with a nonzero book, a shared sound ---- */
static void w32(uint8_t *b, uint32_t o, uint32_t v) { b[o] = (uint8_t)(v >> 24); b[o + 1] = (uint8_t)(v >> 16); b[o + 2] = (uint8_t)(v >> 8); b[o + 3] = (uint8_t)v; }
static void w16(uint8_t *b, uint32_t o, uint32_t v) { b[o] = (uint8_t)(v >> 8); b[o + 1] = (uint8_t)v; }
enum { FILE_ = 0x14, BNK = 0x40, INST = 0x60, SND0 = 0x80, SND1 = 0x90, SND2 = 0xA0, WAVE0 = 0xB0, LOOP0 = 0xE0, BOOK0 = 0x110, WAVE1 = 0x1A0, RLOOP = 0x1C0, LEN = 0x1E0 };
static void build(uint8_t *c, uint8_t *tbl)
{
    memset(c, 0, LEN);
    w32(c, 0, 1); w32(c, 4, 0x800000 | FILE_);
    w16(c, FILE_, 0x4231); w16(c, FILE_ + 2, 1); w32(c, FILE_ + 4, 0x800000 | BNK);
    w16(c, BNK, 1); w32(c, BNK + 4, 22050); w32(c, BNK + 12, 0x800000 | INST);
    w16(c, INST + 14, 3);
    w32(c, INST + 16, SND0); w32(c, INST + 20, SND1); w32(c, INST + 24, SND2);
    w32(c, SND0 + 8, WAVE0); w32(c, SND1 + 8, WAVE1); w32(c, SND2 + 8, WAVE0); /* the third sound shares the first wave */
    w32(c, WAVE0, 0); w32(c, WAVE0 + 4, 18); c[WAVE0 + 8] = N64C_AL_ADPCM_WAVE; w32(c, WAVE0 + 12, LOOP0); w32(c, WAVE0 + 16, BOOK0);
    w32(c, LOOP0, 16); w32(c, LOOP0 + 4, 32); w32(c, LOOP0 + 8, 2);
    for (int i = 0; i < 16; i++) w16(c, LOOP0 + 12 + 2 * i, (uint32_t)(100 + i));
    w32(c, BOOK0, 2); w32(c, BOOK0 + 4, 1);
    for (int i = 0; i < 16; ++i) w16(c, BOOK0 + 8 + 2 * i, i < 8 ? 128 : 256);
    w32(c, WAVE1, 18); w32(c, WAVE1 + 4, 8); c[WAVE1 + 8] = N64C_AL_RAW16_WAVE; w32(c, WAVE1 + 12, RLOOP);
    w32(c, RLOOP, 1); w32(c, RLOOP + 4, 3); w32(c, RLOOP + 8, 5);
    /* frame 0: scale 2, predictor 0; residual nibbles 1,-1,7,-8,0,... ; frame 1 the same with scale 12 */
    tbl[0] = 0x20; tbl[1] = 0x1F; tbl[2] = 0x78; tbl[3] = 0x00; tbl[4] = 0x00;
    memset(tbl + 5, 0, 4);
    tbl[9] = 0xC0; tbl[10] = 0x1F; tbl[11] = 0x78; memset(tbl + 12, 0, 6);
    for (int i = 0; i < 4; i++) { tbl[18 + 2 * i] = (uint8_t)(0xFF - i); tbl[19 + 2 * i] = (uint8_t)(0x10 * i + 1); } /* big endian halfwords */
}
/* A lazy bank holds an ADPCM wave undecoded until it is first played, then gives the same samples as the eager bank, and
 * owns its containers: they may be changed or freed after the load. */
static void lazy_bank(void)
{
    uint8_t c[LEN], tbl[26], copy_c[LEN], copy_tbl[26];
    build(c, tbl);
    MixerBank *eager = mixer_bank_load(c, LEN, tbl, sizeof tbl);
    memcpy(copy_c, c, sizeof c);
    memcpy(copy_tbl, tbl, sizeof tbl);
    MixerBank *lazy = mixer_bank_load_lazy(copy_c, LEN, copy_tbl, sizeof copy_tbl);
    memset(copy_c, 0xEE, sizeof copy_c); /* the caller's containers are gone */
    memset(copy_tbl, 0xEE, sizeof copy_tbl);
    CHECK(eager && lazy && mixer_bank_count(lazy) == mixer_bank_count(eager));
    if (eager && lazy) {
        const MixerWave *ea = mixer_bank_find(eager, WAVE0), *la = mixer_bank_find(lazy, WAVE0);
        const MixerWave *er = mixer_bank_find(eager, WAVE1), *lr = mixer_bank_find(lazy, WAVE1);
        CHECK(ea && la && er && lr);
        CHECK(la && !la->pcm && !la->loopPcm && la->lazy && la->count == 32 && la->loopStart == 16 && la->loopEnd == 32 &&
              la->loopCount == 2);
        CHECK(lr && lr->pcm && !lr->lazy); /* a raw wave is decoded at load */
        CHECK(la && ea && mixer_wave_ready(la) == la->pcm && la->pcm && la->loopPcm);
        CHECK(la && ea && same(la->pcm, ea->pcm, 32, "lazy wave", WAVE0));
        CHECK(la && ea && la->loopPcm && same(la->loopPcm, ea->loopPcm, 16, "lazy loop", WAVE0));
        const int16_t *again = la ? la->pcm : NULL;
        CHECK(la && mixer_wave_ready(la) == again); /* a second ask decodes nothing */
        CHECK(lr && mixer_wave_ready(lr) == lr->pcm);
        CHECK(!mixer_wave_ready(NULL));
    }
    mixer_bank_free(eager);
    mixer_bank_free(lazy);
    /* a wave that does not decode is found when played, and nothing is left behind */
    build(c, tbl);
    tbl[0] = 0x21; /* predictor 1 of a one-predictor book */
    MixerBank *bad = mixer_bank_load_lazy(c, LEN, tbl, sizeof tbl);
    CHECK(bad);
    if (bad) {
        const MixerWave *w = mixer_bank_find(bad, WAVE0);
        CHECK(w && !mixer_wave_ready(w) && !w->pcm);
        mixer_bank_free(bad);
    }
}
static void synthetic(void)
{
    uint8_t c[LEN], tbl[26];
    build(c, tbl);
    MixerBank *b = mixer_bank_load(c, LEN, tbl, sizeof tbl);
    CHECK(b && mixer_bank_count(b) == 2);
    if (b) {
        const MixerWave *a = mixer_bank_find(b, WAVE0), *r = mixer_bank_find(b, WAVE1);
        CHECK(a && r && mixer_bank_wave(b, 0) == a && mixer_bank_wave(b, 1) == r && !mixer_bank_wave(b, 2) && !mixer_bank_find(b, 4));
#ifdef RAGE_NATIVE_RELEASE_AUDIO
        const uintptr_t mapped = 0x00800000;
        CHECK(release_audio_wave(b, mapped, LEN, mapped + WAVE0) == a);
        CHECK(release_audio_wave(b, mapped, LEN, mapped + WAVE1) == r);
        CHECK(!release_audio_wave(b, mapped, LEN, mapped + WAVE0 + 4));
        CHECK(!release_audio_wave(b, mapped, LEN, mapped - 1));
        CHECK(!release_audio_wave(b, mapped, LEN, mapped + LEN));
        CHECK(!release_audio_wave(b, 0, LEN, WAVE0));
#endif
        CHECK(a && a->count == 32 && same(a->pcm, vector_expected, 32, "wave", WAVE0));
        CHECK(a && a->loopStart == 16 && a->loopEnd == 32 && a->loopCount == 2 && a->loopPcm);
        CHECK(a && a->loopPcm && same(a->loopPcm, vector_wrap, 16, "loop", WAVE0));
        CHECK(vector_expected[16] != vector_wrap[0]);
        CHECK(r && r->count == 4 && r->pcm[0] == (int16_t)0xFF01 && r->pcm[1] == (int16_t)0xFE11 && r->pcm[2] == (int16_t)0xFD21 && r->pcm[3] == (int16_t)0xFC31);
        CHECK(r && r->loopStart == 1 && r->loopEnd == 3 && r->loopCount == 5 && r->loopPcm == NULL);
        mixer_bank_free(b);
    }
    /* refusals: nothing is returned for a malformed bank */
    CHECK(mixer_bank_load(c, LEN, tbl, 17) == NULL);              /* the ADPCM wave runs out of the table */
    CHECK(mixer_bank_load(c, WAVE1 + 8, tbl, sizeof tbl) == NULL); /* the container is cut inside the raw wave record */
    c[BOOK0 + 3] = 4;                                              /* order 4 */
    CHECK(mixer_bank_load(c, LEN, tbl, sizeof tbl) == NULL);
    c[BOOK0 + 3] = 2;
    tbl[0] = 0x21;                                                 /* predictor 1 of a one-predictor book */
    CHECK(mixer_bank_load(c, LEN, tbl, sizeof tbl) == NULL);
    tbl[0] = 0x20;
    w32(c, LOOP0 + 4, 40);                                         /* loop end beyond the 32 decoded samples */
    CHECK(mixer_bank_load(c, LEN, tbl, sizeof tbl) == NULL);
    mixer_bank_free(NULL);
}

int main(void)
{
    synthetic();
    lazy_bank();
    if (fails) { printf("%d failure(s)\n", fails); return 1; }
    puts("mixer_adpcm ok");
    return 0;
}
