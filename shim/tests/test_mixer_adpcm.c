/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Compare a synthetic bank with the vendored HLE reference at test time. */
#include "../mixer/mixer_bank.h"
#include "../mixer/mixer_ctl.h"
#ifdef RAGE_NATIVE_RELEASE_AUDIO
#include "../mixer/release_audio_bank.h"
#endif
#include "n64a_abi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

/* ---- the reference: the vendored interpreter ---- */
enum { RAM = 1 << 20, LIST = 0x1000, STATE = 0x4000, BOOK = 0x4400, LOOPSTATE = 0x4800, SRC = 0x10000, DST = 0x80000 };
enum { OP_ADPCM = 1, OP_LOAD = 4, OP_SAVE = 6, OP_SETBUF = 8, OP_LOADADPCM = 11, OP_SETLOOP = 15 };
enum { F_INIT = 1, F_LOOP = 2, CHUNK = 48 /* frames per run: 432 bytes in, 1568 bytes out of the 4 KiB working memory */ };
static uint8_t *ram;
static uint32_t nwords;
static void put_u8(uint32_t a, uint8_t v) { ram[a ^ 3u] = v; }
static void put_s16(uint32_t a, int16_t v) { memcpy(ram + (a ^ 2u), &v, 2); }
static void put_u32(uint32_t a, uint32_t v) { for (int i = 0; i < 4; i++) put_u8(a + (uint32_t)i, (uint8_t)(v >> (24 - 8 * i))); }
static void cmd(unsigned op, unsigned flags, unsigned w1lo, uint32_t w2)
{
    put_u32(LIST + 8 * nwords, (op << 24) | (flags << 16) | (w1lo & 0xffff));
    put_u32(LIST + 8 * nwords + 4, w2);
    nwords++;
}
static void setbuff(unsigned in, unsigned out, unsigned count) { cmd(OP_SETBUF, 0, in, ((uint32_t)out << 16) | count); }
static int transport_src(void *user, uint32_t addr) { (void)user; return addr >= SRC && addr < SRC + 0x1000; }

/* Decodes frames 9-byte frames at src the way the game's audio library drives the interpreter: the book loaded once,
 * then runs of CHUNK frames, the decoder state carried through guest memory between runs. state NULL starts from
 * silence (A_INIT); otherwise the first run takes it as a loop state (A_LOOP at the A_SETLOOP address). */
static void reference(const uint8_t *src, size_t frames, const int16_t *book, int np, const int16_t *state, int16_t *out)
{
    for (int i = 0; i < np * 16; i++) put_s16(BOOK + 2u * (uint32_t)i, book[i]);
    if (state) for (int i = 0; i < 16; i++) put_s16(LOOPSTATE + 2u * (uint32_t)i, state[i]);
    for (size_t f = 0; f < frames; f += CHUNK) {
        size_t n = frames - f < CHUNK ? frames - f : CHUNK;
        memcpy(ram + SRC, src + 9 * f, 9 * n);
        nwords = 0;
        cmd(OP_LOADADPCM, 0, (unsigned)np * 32, BOOK);
        cmd(OP_SETLOOP, 0, 0, LOOPSTATE);
        setbuff(0x000, 0x200, (unsigned)(9 * n + 7) & ~7u);
        cmd(OP_LOAD, 0, 0, SRC);
        setbuff(0x000, 0x200, (unsigned)(32 * n));
        cmd(OP_ADPCM, f ? 0 : state ? F_LOOP : F_INIT, 0, STATE);
        setbuff(0x200, 0x200, (unsigned)(32 + 32 * n));
        cmd(OP_SAVE, 0, 0, DST);
        N64aAbi *a = n64a_abi_create(N64A_FLAVOUR_AUDIO);
        n64a_abi_set_transport(a, transport_src, NULL);
        CHECK(a && n64a_abi_run(a, ram, LIST, 8 * nwords) == 0);
        n64a_abi_destroy(a);
        for (size_t i = 0; i < 16 * n; i++) out[16 * f + i] = n64a_ram_s16(ram, DST + 32 + 2u * (uint32_t)i);
    }
}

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
        int16_t book[16], state[16], expected[32], wrap[16];
        for (int i = 0; i < 16; ++i) {
            book[i] = i < 8 ? 128 : 256;
            state[i] = 100 + i;
        }
        reference(tbl, 2, book, 1, NULL, expected);
        reference(tbl + 9, 1, book, 1, state, wrap);
        CHECK(a && a->count == 32 && same(a->pcm, expected, 32, "wave", WAVE0));
        CHECK(a && a->loopStart == 16 && a->loopEnd == 32 && a->loopCount == 2 && a->loopPcm);
        CHECK(a && a->loopPcm && same(a->loopPcm, wrap, 16, "loop", WAVE0));
        CHECK(expected[16] != wrap[0]);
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
    ram = calloc(1, RAM);
    if (!ram) return 1;
    synthetic();
    free(ram);
    if (fails) { printf("%d failure(s)\n", fails); return 1; }
    puts("mixer_adpcm ok");
    return 0;
}
