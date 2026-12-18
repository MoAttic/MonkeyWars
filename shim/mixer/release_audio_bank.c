/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "release_audio_bank.h"

#include <stdio.h>
#include <stdlib.h>

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

const MixerWave *release_audio_wave(const MixerBank *bank, uintptr_t base,
                                    size_t extent, uintptr_t table)
{
    if (!base || table < base || table - base >= extent || table - base > UINT32_MAX)
        return NULL;
    return mixer_bank_find(bank, (uint32_t)(table - base));
}

MixerBank *release_audio_load_reader(ReleaseAudioRead read, void *context, size_t length,
                                     uint32_t section_table, size_t *extent)
{
    /* The first four words give CTL start, CTL end, TBL start and TBL end. */
    *extent = 0;
    MixerBank *bank = NULL;
    uint8_t header[16];
    if (section_table > length || sizeof header > length - section_table ||
        read(context, section_table, header, sizeof header))
        return NULL;
    const uint32_t ctl = be32(header), ctl_end = be32(header + 4);
    const uint32_t tbl = be32(header + 8), tbl_end = be32(header + 12);
    if (ctl < section_table + sizeof header || ctl >= ctl_end ||
        ctl_end != tbl || tbl >= tbl_end || tbl_end > length)
        return NULL;
    const size_t ctl_size = ctl_end - ctl, tbl_size = tbl_end - tbl;
    uint8_t *bytes = malloc(tbl_end - ctl);
    if (!bytes) return NULL;
    if (!read(context, ctl, bytes, tbl_end - ctl)) {
        /* Waves are decoded when first played: a bank holds its sounds as the 9 bytes per 16 samples the cartridge has. */
        bank = mixer_bank_load_lazy(bytes, ctl_size, bytes + ctl_size, tbl_size);
        if (bank && mixer_bank_count(bank)) *extent = ctl_size;
        else {
            mixer_bank_free(bank);
            bank = NULL;
        }
    }
    free(bytes);
    return bank;
}

static int read_cart(void *context, uint32_t offset, void *out, uint32_t bytes)
{
    FILE *file = context;
    return fseek(file, (long)offset, SEEK_SET) || fread(out, 1, bytes, file) != bytes;
}

MixerBank *release_audio_load_cart(const char *path, uint32_t section_table, size_t *extent)
{
    *extent = 0;
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    const long length = fseek(file, 0, SEEK_END) ? -1 : ftell(file);
    MixerBank *bank = length < 0 ? NULL :
        release_audio_load_reader(read_cart, file, (size_t)length, section_table, extent);
    fclose(file);
    return bank;
}
