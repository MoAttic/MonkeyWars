/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Control bank byte-order map: a hand-built big-endian container (one file, one bank, two instruments sharing a sound,
 * an ADPCM wave with loop and book, a raw wave) mapped field by field, malformed offsets refused, and, when
 * N64C_TEST_ROM names the game ROM, the game's own control bank (ROM 0x28B264, 58028 bytes, two files) mapped. */
#include "../../code/audio/native_alctl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
enum { AL_ADPCM_WAVE = 0, AL_RAW16_WAVE = 1 };

static void w32(u8 *b, u32 o, u32 v) { b[o] = (u8)(v >> 24); b[o + 1] = (u8)(v >> 16); b[o + 2] = (u8)(v >> 8); b[o + 3] = (u8)v; }
static void w16(u8 *b, u32 o, u32 v) { b[o] = (u8)(v >> 8); b[o + 1] = (u8)v; }

static void synthetic(void)
{
    enum { FILE_ = 0x14, BANK = 0x40, INST0 = 0x60, INST1 = 0xA0, SND0 = 0xE0, SND1 = 0xF0, ENV = 0x100, KEY = 0x110,
           WAVE0 = 0x120, LOOP = 0x140, BOOK = 0x170, WAVE1 = 0x1A0, RLOOP = 0x1C0, LEN = 0x200 };
    u8 c[LEN] = {0};
    w32(c, 0, 1);
    w32(c, 4, 0x800000 | FILE_);
    w32(c, 12, 0);
    w16(c, FILE_, 0x4231);
    w16(c, FILE_ + 2, 1);
    w32(c, FILE_ + 4, 0x800000 | BANK);
    w16(c, BANK, 2);             /* two instruments */
    c[BANK + 2] = 5;
    w32(c, BANK + 4, 22050);
    w32(c, BANK + 8, 0);         /* no percussion */
    w32(c, BANK + 12, 0x800000 | INST0);
    w32(c, BANK + 16, 0x800000 | INST1);
    c[INST0] = 100; c[INST0 + 1] = 64; c[INST0 + 2] = 9; c[INST0 + 11] = 3;
    w16(c, INST0 + 12, 200); w16(c, INST0 + 14, 2);
    w32(c, INST0 + 16, SND0); w32(c, INST0 + 20, SND1);
    c[INST1 + 1] = 7; w16(c, INST1 + 12, 0xFFFE); w16(c, INST1 + 14, 1);
    w32(c, INST1 + 16, SND0);    /* shared with instrument 0 */
    w32(c, SND0, ENV); w32(c, SND0 + 4, KEY); w32(c, SND0 + 8, WAVE0);
    c[SND0 + 12] = 64; c[SND0 + 13] = 127; c[SND0 + 14] = 2;
    w32(c, SND1, ENV); w32(c, SND1 + 4, 0); w32(c, SND1 + 8, WAVE1);
    w32(c, ENV, 1000); w32(c, ENV + 4, 2000); w32(c, ENV + 8, 0x12345678);
    c[ENV + 12] = 127; c[ENV + 13] = 100;
    c[KEY] = 1; c[KEY + 1] = 127; c[KEY + 2] = 20; c[KEY + 3] = 90; c[KEY + 4] = 60; c[KEY + 5] = 0xF6;
    w32(c, WAVE0, 0x4000); w32(c, WAVE0 + 4, 9000); c[WAVE0 + 8] = AL_ADPCM_WAVE; c[WAVE0 + 9] = 1;
    w32(c, WAVE0 + 12, LOOP); w32(c, WAVE0 + 16, BOOK);
    w32(c, LOOP, 16); w32(c, LOOP + 4, 4000); w32(c, LOOP + 8, 3);
    for (int i = 0; i < 16; i++) w16(c, LOOP + 12 + 2 * i, 0xFF00u + (unsigned)i);
    w32(c, BOOK, 2); w32(c, BOOK + 4, 2);
    for (int i = 0; i < 32; i++) w16(c, BOOK + 8 + 2 * i, (unsigned)(i * 257 - 4000) & 0xFFFFu);
    w32(c, WAVE1, 0x8000); w32(c, WAVE1 + 4, 512); c[WAVE1 + 8] = AL_RAW16_WAVE;
    w32(c, WAVE1 + 12, RLOOP);
    w32(c, RLOOP, 8); w32(c, RLOOP + 4, 200); w32(c, RLOOP + 8, 0xFFFFFFFF);

    u32 off = 0;
    CHECK(native_al_ctl_file(c, LEN, 0, &off) == 1 && off == FILE_);
    CHECK(native_al_ctl_file(c, LEN, 1, &off) == 0);
    CHECK(native_al_ctl_file(c, LEN, 0, NULL) == 1);
    u8 bad[LEN];
    /* byte-order map of the same container: field starts carry their width, bytes and the key map stay 0 */
    u8 wm[LEN];
    w32(c, BOOK + 4, 1);                      /* one predictor: the book ends at BOOK + 40 */
    CHECK(native_al_ctl_widths(c, LEN, wm));
    CHECK(wm[0] == 4 && wm[4] == 4 && wm[8] == 4 && wm[12] == 0);
    CHECK(wm[FILE_] == 2 && wm[FILE_ + 2] == 2 && wm[FILE_ + 4] == 4);
    CHECK(wm[BANK] == 2 && wm[BANK + 2] == 0 && wm[BANK + 4] == 4 && wm[BANK + 8] == 4 && wm[BANK + 16] == 4);
    CHECK(wm[INST0] == 0 && wm[INST0 + 12] == 2 && wm[INST0 + 14] == 2 && wm[INST0 + 20] == 4 && wm[INST1 + 16] == 4);
    CHECK(wm[SND0 + 8] == 4 && wm[SND0 + 12] == 0 && wm[ENV + 8] == 4 && wm[ENV + 12] == 0);
    for (int i = 0; i < 6; i++) CHECK(wm[KEY + i] == 0);
    CHECK(wm[WAVE0 + 4] == 4 && wm[WAVE0 + 8] == 0 && wm[WAVE0 + 16] == 4 && wm[LOOP + 12] == 4 && wm[LOOP + 40] == 4 && wm[LOOP + 42] == 0);
    CHECK(wm[BOOK + 4] == 4 && wm[BOOK + 8] == 4 && wm[BOOK + 36] == 4 && wm[BOOK + 38] == 0 && wm[BOOK + 40] == 0);
    CHECK(wm[WAVE1 + 12] == 4 && wm[WAVE1 + 16] == 0 && wm[RLOOP + 8] == 4 && wm[RLOOP + 12] == 0);
    memcpy(bad, c, LEN);
    w32(bad, INST1 + 16, SND0 + 2);
    CHECK(!native_al_ctl_widths(bad, LEN, wm));
    memcpy(bad, c, LEN);
    w32(bad, SND1 + 8, LEN - 8);  /* wave record running past the end */
    CHECK(!native_al_ctl_widths(bad, LEN, wm));
}

static void game_bank(const char *romPath)
{
    FILE *fp = fopen(romPath, "rb");
    if (!fp) { printf("skip: cannot open %s\n", romPath); return; }
    enum { BASE = 0x28B264, LEN = 0x299510 - 0x28B264 };
    u8 *c = malloc(LEN);
    if (!c || fseek(fp, BASE, SEEK_SET) || fread(c, 1, LEN, fp) != LEN) { printf("skip: short ROM\n"); fclose(fp); free(c); return; }
    fclose(fp);
    CHECK(native_al_ctl_file(c, LEN, 0, NULL) == 2);
    u8 *wm = malloc(LEN);
    CHECK(wm && native_al_ctl_widths(c, LEN, wm));
    if (wm) {
        size_t fields = 0;
        for (u32 i = 0; i < LEN; i++) fields += wm[i] != 0;
        printf("game bank byte-order map: %zu multibyte fields\n", fields);
        CHECK(wm[0] == 4 && wm[0x14] == 2 && wm[0x18] == 4 && wm[0x38EC] == 2);
    }
    free(wm);
    free(c);
}

int main(void)
{
    synthetic();
    const char *rom = getenv("N64C_TEST_ROM");
    if (rom) game_bank(rom);
    else printf("N64C_TEST_ROM not set: game bank map skipped\n");
    if (fails) { printf("%d failures\n", fails); return 1; }
    printf("alctl ok\n");
    return 0;
}
