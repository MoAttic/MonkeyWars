/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The control bank is read where the caller's audio section table says, whichever cartridge version that is. */
#include "../mixer/release_audio_bank.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FILE_ = 0x14, BANK = 0x20, INST = 0x30, SOUND = 0x50, ENVELOPE = 0x60, KEY = 0x70, WAVE = 0x80, CTL = 0x100 };
enum { US = 0x1000, OTHER = 0x1800, CART = 0x2000 };

static void be32(uint8_t *data, unsigned offset, uint32_t value)
{
    for (unsigned i = 0; i < 4; i++) data[offset + i] = value >> (24 - 8 * i);
}

/* Header words (CTL start, CTL end, TBL start, TBL end) at the table, then the same one-sound bank the game players use. */
static void put_bank(uint8_t *cart, uint32_t table)
{
    uint8_t *ctl = cart + table + 16;
    const uint8_t tbl[] = {0x40, 0, 0x40, 0, 0x40, 0, 0x40, 0};
    be32(cart, table, table + 16);
    be32(cart, table + 4, table + 16 + CTL);
    be32(cart, table + 8, table + 16 + CTL);
    be32(cart, table + 12, table + 16 + CTL + sizeof tbl);
    be32(ctl, 0, 1);
    be32(ctl, 4, FILE_);
    ctl[FILE_ + 3] = 1;
    ctl[BANK + 1] = 1;
    be32(ctl, BANK + 4, 2000);
    ctl[INST] = 127; ctl[INST + 1] = 64; ctl[INST + 2] = 64;
    ctl[INST + 15] = 1;
    be32(ctl, FILE_ + 4, BANK);
    be32(ctl, BANK + 12, INST);
    be32(ctl, INST + 16, SOUND);
    be32(ctl, SOUND, ENVELOPE);
    be32(ctl, SOUND + 4, KEY);
    be32(ctl, SOUND + 8, WAVE);
    ctl[SOUND + 12] = 64; ctl[SOUND + 13] = 127;
    be32(ctl, ENVELOPE + 4, (uint32_t)-1);
    be32(ctl, ENVELOPE + 8, 2000);
    ctl[ENVELOPE + 12] = 127;
    ctl[KEY + 1] = 127; ctl[KEY + 2] = 60; ctl[KEY + 3] = 60; ctl[KEY + 4] = 60;
    be32(ctl, WAVE + 4, 8);
    ctl[WAVE + 8] = 1;
    memcpy(ctl + CTL, tbl, sizeof tbl);
}

static int read_image(void *context, uint32_t offset, void *out, uint32_t bytes)
{
    if (offset > CART || bytes > CART - offset) return 1;
    memcpy(out, (const uint8_t *)context + offset, bytes);
    return 0;
}

int main(int argc, char **argv)
{
    static uint8_t cart[CART];
    MixerBank *bank;
    size_t extent = 0;
    assert(argc == 2);
    put_bank(cart, OTHER);
    FILE *file = fopen(argv[1], "wb");
    assert(file && fwrite(cart, 1, CART, file) == CART && !fclose(file));
    bank = release_audio_load_cart(argv[1], OTHER, &extent);
    assert(bank && extent == CTL);
    mixer_bank_free(bank);
    assert(!release_audio_load_cart(argv[1], US, &extent) && !extent);
    remove(argv[1]);
    /* A cartridge whose table is not at the first version's address loads from its own table... */
    bank = release_audio_load_reader(read_image, cart, CART, OTHER, &extent);
    assert(bank && extent == CTL);
    mixer_bank_free(bank);
    /* ...and the first version's address, which holds no bank here, is refused rather than guessed around. */
    extent = 0;
    assert(!release_audio_load_reader(read_image, cart, CART, US, &extent) && !extent);
    return 0;
}
