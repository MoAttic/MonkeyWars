/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The program tables decoded from a control container (mixer_tree.h): the fields of a hand built container read
 * back, shared records linked once, and malformed containers refused with nothing allocated. Run under ASan and
 * UBSan with leak detection for the refusals. */
#include "../mixer/mixer_bank.h"
#include "../mixer/mixer_ctl.h"
#include "../mixer/mixer_tree.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void w32(uint8_t *b, uint32_t o, uint32_t v) { b[o] = (uint8_t)(v >> 24); b[o + 1] = (uint8_t)(v >> 16); b[o + 2] = (uint8_t)(v >> 8); b[o + 3] = (uint8_t)v; }
static void w16(uint8_t *b, uint32_t o, uint32_t v) { b[o] = (uint8_t)(v >> 8); b[o + 1] = (uint8_t)v; }

enum {
    FILE_ = 0x14, BNK = 0x40, INST = 0x60, SND0 = 0x80, SND1 = 0x90, WAVE0 = 0xA0, WAVE1 = 0xC0, ENV = 0xE0, KEY = 0xF2,
    PERC = 0x100, SND2 = 0x120, LEN = 0x130
};
/* One file, one bank with a percussion instrument and one instrument of three sounds. The first and third sound are
 * the same record. Two raw waves, one envelope shared by two sounds, one key map at a 2 byte aligned offset. */
static void build(uint8_t *c)
{
    memset(c, 0, LEN);
    w32(c, 0, 1); w32(c, 4, 0x800000 | FILE_);
    w16(c, FILE_, 0x4231); w16(c, FILE_ + 2, 1); w32(c, FILE_ + 4, 0x800000 | BNK);
    w16(c, BNK, 1); w32(c, BNK + 4, 22050); w32(c, BNK + 8, 0x800000 | PERC); w32(c, BNK + 12, 0x800000 | INST);
    c[INST] = 100; c[INST + 1] = 70; c[INST + 2] = 9; w16(c, INST + 12, 300); w16(c, INST + 14, 3);
    w32(c, INST + 16, 0x800000 | SND0); w32(c, INST + 20, 0x800000 | SND1); w32(c, INST + 24, 0x800000 | SND0);
    w32(c, SND0, 0x800000 | ENV); w32(c, SND0 + 4, 0x800000 | KEY); w32(c, SND0 + 8, 0x800000 | WAVE0);
    c[SND0 + 12] = 64; c[SND0 + 13] = 120; c[SND0 + 14] = 3;
    w32(c, SND1, 0x800000 | ENV); w32(c, SND1 + 8, 0x800000 | WAVE1); c[SND1 + 12] = 10; c[SND1 + 13] = 11;
    w32(c, WAVE0, 0); w32(c, WAVE0 + 4, 4); c[WAVE0 + 8] = N64C_AL_RAW16_WAVE;
    w32(c, WAVE1, 4); w32(c, WAVE1 + 4, 4); c[WAVE1 + 8] = N64C_AL_RAW16_WAVE;
    w32(c, ENV, 1000); w32(c, ENV + 4, 2000); w32(c, ENV + 8, 3000); c[ENV + 12] = 127; c[ENV + 13] = 90;
    c[KEY] = 1; c[KEY + 1] = 127; c[KEY + 2] = 20; c[KEY + 3] = 60; c[KEY + 4] = 40; c[KEY + 5] = (uint8_t)-5;
    c[PERC] = 50; w16(c, PERC + 14, 1); w32(c, PERC + 16, 0x800000 | SND2);
    w32(c, SND2, 0); w32(c, SND2 + 4, 0); w32(c, SND2 + 8, 0x800000 | WAVE1); c[SND2 + 12] = 1;
}

static void fields(void)
{
    uint8_t c[LEN], tbl[8] = {0, 1, 0, 2, 0, 3, 0, 4};
    build(c);
    MixerBank *b = mixer_bank_load(c, LEN, tbl, sizeof tbl);
    CHECK(b != NULL);
    if (!b) return;
    const MixerTree *t = mixer_bank_tree(b);
    CHECK(t && mixer_tree_file_count(t) == 1 && mixer_tree_file_offset(t, 0) == FILE_ && mixer_tree_file_programs(t, 0) == 1);
    CHECK(mixer_tree_head(t, 0) == 1 && mixer_tree_head(t, 1) == (0x800000u | FILE_) && mixer_tree_head(t, 2) == 0 &&
          mixer_tree_head(t, 3) == 0 && mixer_tree_head(t, 4) == 0 && mixer_tree_head(NULL, 0) == 0);
    const MixerProgramBank *p = mixer_tree_file_program(t, 0, 0);
    CHECK(p && p == mixer_tree_program(t, BNK) && p->sampleRate == 22050 && p->instrumentCount == 1);
    CHECK(!mixer_tree_file_program(t, 0, 1) && !mixer_tree_file_program(t, 1, 0) && !mixer_tree_program(t, BNK + 4));
    const MixerInstrument *i = p ? p->instruments[0] : NULL;
    CHECK(i && i == mixer_tree_instrument(t, INST) && i->volume == 100 && i->pan == 70 && i->priority == 9 &&
          i->bendRange == 300 && i->soundCount == 3);
    CHECK(p && p->percussion == mixer_tree_instrument(t, PERC) && p->percussion && p->percussion->soundCount == 1);
    if (i && i->soundCount == 3) {
        const MixerSound *s0 = i->sounds[0], *s1 = i->sounds[1];
        CHECK(s0 && s0 == i->sounds[2] && s0 == mixer_tree_sound(t, SND0) && s1 == mixer_tree_sound(t, SND1));
        CHECK(s0 && s0->pan == 64 && s0->volume == 120 && s0->flags == 3 && s0->wave == mixer_bank_find(b, WAVE0));
        CHECK(s0 && s0->envelope && s0->envelope == (s1 ? s1->envelope : NULL));
        CHECK(s0 && s0->envelope && s0->envelope->attack == 1000 && s0->envelope->decay == 2000 &&
              s0->envelope->release == 3000 && s0->envelope->attackVolume == 127 && s0->envelope->decayVolume == 90);
        CHECK(s0 && s0->keyMap && s0->keyMap->velocityMin == 1 && s0->keyMap->velocityMax == 127 &&
              s0->keyMap->keyMin == 20 && s0->keyMap->keyMax == 60 && s0->keyMap->keyBase == 40 && s0->keyMap->detune == -5);
        CHECK(s1 && !s1->keyMap && s1->wave == mixer_bank_find(b, WAVE1));
    }
    CHECK(!mixer_tree_sound(t, SND0 + 4) && !mixer_tree_instrument(t, 0) && !mixer_tree_sound(NULL, SND0));
    mixer_bank_free(b);
}

/* Every refusal returns NULL, and the run under the sanitizers shows the partial tables were freed. */
static void refused(const uint8_t *c, size_t len, const uint8_t *tbl, size_t tblLen, const char *what)
{
    MixerBank *b = mixer_bank_load(c, len, tbl, tblLen);
    if (b) { printf("FAIL %s: loaded\n", what); fails++; mixer_bank_free(b); }
}

static void corrupt(void)
{
    uint8_t c[LEN], tbl[8] = {0};
    build(c);
    refused(c, 0, tbl, sizeof tbl, "empty");
    refused(NULL, LEN, tbl, sizeof tbl, "null");
    refused(c, 3, tbl, sizeof tbl, "no header");
    build(c); w32(c, 0, 0);             refused(c, LEN, tbl, sizeof tbl, "no files");
    build(c); w32(c, 0, 257);           refused(c, LEN, tbl, sizeof tbl, "too many files");
    build(c); w32(c, 4, LEN);           refused(c, LEN, tbl, sizeof tbl, "file offset at the end");
    build(c); w32(c, 4, FILE_ + 1);     refused(c, LEN, tbl, sizeof tbl, "unaligned file");
    build(c); w16(c, FILE_ + 2, 257);   refused(c, LEN, tbl, sizeof tbl, "too many banks");
    build(c); w16(c, FILE_ + 2, 0x7FFF); refused(c, LEN, tbl, sizeof tbl, "bank list leaves the buffer");
    build(c); w16(c, BNK, 0xFFFF);      refused(c, LEN, tbl, sizeof tbl, "negative instrument count");
    build(c); w16(c, BNK, 4097);        refused(c, LEN, tbl, sizeof tbl, "too many instruments");
    build(c); w16(c, INST + 14, 4097);  refused(c, LEN, tbl, sizeof tbl, "too many sounds");
    build(c); w16(c, INST + 14, 0x1000); refused(c, LEN, tbl, sizeof tbl, "sound list leaves the buffer");
    build(c); w32(c, BNK + 12, 0x800000 | (LEN - 4)); refused(c, LEN, tbl, sizeof tbl, "instrument record cut");
    build(c); w32(c, INST + 16, 0x800000 | (LEN - 8)); refused(c, LEN, tbl, sizeof tbl, "sound record cut");
    build(c); w32(c, SND0, 0x800000 | (LEN - 8)); refused(c, LEN, tbl, sizeof tbl, "envelope record cut");
    build(c); w32(c, SND0 + 4, 0x800000 | (LEN - 4)); refused(c, LEN, tbl, sizeof tbl, "key map record cut");
    build(c); w32(c, SND0, 0x800000 | (ENV + 2)); refused(c, LEN, tbl, sizeof tbl, "unaligned envelope");
    build(c); w32(c, SND0, 0x800000 | SND1); refused(c, LEN, tbl, sizeof tbl, "one offset read as two record types");
    build(c); w32(c, SND0 + 8, 0x800000 | (WAVE0 + 4)); refused(c, LEN, tbl, sizeof tbl, "link to no wave");
    build(c); w32(c, INST + 16, 0x800000 | BNK); refused(c, LEN, tbl, sizeof tbl, "sound link names a bank");
    /* 900 instruments 4 bytes apart that each claim 4096 sound links over the same bytes: 4 million links in a 16 KiB
     * container. Every read is in range, so only the cap on the number of links refuses it. */
    {
        enum { BIG = 0x4000, FIRST = 0x2000, COUNT = 900 };
        uint8_t *big = calloc(1, BIG);
        if (!big) { fails++; return; }
        w32(big, 0, 1); w32(big, 4, 0x800000 | FILE_);
        w16(big, FILE_ + 2, 1); w32(big, FILE_ + 4, 0x800000 | BNK);
        w16(big, BNK, COUNT);
        for (uint32_t k = 0; k < COUNT; k++) w32(big, BNK + 12 + 4 * k, FIRST + 4 * k);
        for (uint32_t p = FIRST; p < FIRST + 0x1000; p += 4) { big[p + 2] = 0x10; big[p + 3] = 0x00; }
        refused(big, BIG, tbl, sizeof tbl, "overlapping link lists");
        free(big);
    }
    /* every truncation, and every single byte replaced by a few values, either loads or is refused: no crash, no leak */
    build(c);
    for (size_t n = 0; n <= LEN; n++) { MixerBank *b = mixer_bank_load(c, n, tbl, sizeof tbl); mixer_bank_free(b); }
    static const uint8_t values[] = {0x00, 0x01, 0x7F, 0x80, 0xFF};
    for (size_t at = 0; at < LEN; at++)
        for (size_t v = 0; v < sizeof values; v++) {
            uint8_t keep = c[at];
            c[at] = values[v];
            MixerBank *b = mixer_bank_load(c, LEN, tbl, sizeof tbl);
            mixer_bank_free(b);
            c[at] = keep;
        }
}

int main(void)
{
    fields();
    corrupt();
    if (fails) { printf("%d failures\n", fails); return 1; }
    printf("mixer tree ok\n");
    return 0;
}
