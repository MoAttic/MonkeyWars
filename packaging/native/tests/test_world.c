/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_world.h"
#include "../../../tests/test_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SKIPPED = 77 };

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* A pack of the given sections: {count, count + 1 offsets, sections}. Returns its length. */
static size_t make_pack(uint8_t *out, const uint8_t *const *sections, const size_t *sizes, size_t count) {
    size_t at = 4 * (count + 2);
    put32(out, (uint32_t)count);
    for (size_t i = 0; i < count; ++i) {
        put32(out + 4 + 4 * i, (uint32_t)at);
        memcpy(out + at, sections[i], sizes[i]);
        at += sizes[i];
    }
    put32(out + 4 + 4 * count, (uint32_t)at);
    return at;
}

/* A texture resource: info, one frame of the given length, and palettes of 512 bytes each. */
static size_t make_texture(uint8_t *out, unsigned format, unsigned log_w, unsigned log_h, size_t frame_bytes,
                           size_t frames, size_t palettes) {
    static uint8_t frame[1 << 16], frame_pack[1 << 17], palette_pack[4096], palette[512];
    uint8_t info[4] = {(uint8_t)format, 0, (uint8_t)log_w, (uint8_t)log_h};
    const uint8_t *frame_sections[4];
    size_t frame_sizes[4];
    for (size_t i = 0; i < frames; ++i) {
        frame_sections[i] = frame;
        frame_sizes[i] = frame_bytes;
    }
    size_t frame_pack_size = make_pack(frame_pack, frame_sections, frame_sizes, frames);
    const uint8_t *palette_sections[4];
    size_t palette_sizes[4];
    for (size_t i = 0; i < palettes; ++i) {
        palette_sections[i] = palette;
        palette_sizes[i] = sizeof palette;
    }
    size_t palette_pack_size = palettes ? make_pack(palette_pack, palette_sections, palette_sizes, palettes) : 0;
    const uint8_t *top[3] = {info, frame_pack, palette_pack};
    size_t top_sizes[3] = {sizeof info, frame_pack_size, palette_pack_size};
    return make_pack(out, top, top_sizes, palettes ? 3 : 2);
}

static void synthetic(void) {
    static uint8_t block[1 << 18];
    InstWorldTexture t;
    size_t n;

    n = make_texture(block, 0, 3, 3, 64, 1, 1); /* CI8 8x8 */
    Test_Check(inst_world_texture_shape(block, n, &t) == 0 && t.format == 0 && t.width == 8 && t.height == 8 &&
                   t.frames == 1 && t.palettes == 1 && t.frame_bytes == 64,
               "a CI8 texture reads");
    n = make_texture(block, 1, 4, 3, 64, 2, 1); /* CI4 16x8: 8 bytes a row */
    Test_Check(inst_world_texture_shape(block, n, &t) == 0 && t.width == 16 && t.height == 8 && t.frames == 2,
               "a CI4 texture of two frames reads");
    n = make_texture(block, 3, 2, 2, 8, 1, 1); /* CI4 with IA16 colours, 4x4: 2 bytes a row */
    Test_Check(inst_world_texture_shape(block, n, &t) == 0 && t.format == 3, "a CI4 texture with IA16 colours reads");
    n = make_texture(block, 2, 2, 2, 64, 1, 0); /* RGBA32 4x4 */
    Test_Check(inst_world_texture_shape(block, n, &t) == 0 && t.palettes == 0, "an RGBA32 texture needs no palette");
    n = make_texture(block, 4, 2, 2, 32, 1, 0); /* RGBA16 4x4 */
    Test_Check(inst_world_texture_shape(block, n, &t) == 0, "an RGBA16 texture reads");
    n = make_texture(block, 5, 2, 2, 16, 1, 0); /* I8 4x4 */
    Test_Check(inst_world_texture_shape(block, n, &t) == 0, "an I8 texture reads");
    n = make_texture(block, 0, 20, 3, 64, 1, 1); /* the log2 sizes stop at 9: 512 */
    Test_Check(inst_world_texture_shape(block, n, &t) == -1 && t.width == 512, "a size past 512 is clamped and the frame is then too short");

    /* every format with one byte too few */
    n = make_texture(block, 0, 3, 3, 63, 1, 1);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "a CI8 frame that is too short is refused");
    n = make_texture(block, 1, 4, 3, 63, 1, 1);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "a CI4 frame that is too short is refused");
    n = make_texture(block, 2, 2, 2, 63, 1, 0);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "an RGBA32 frame that is too short is refused");
    n = make_texture(block, 4, 2, 2, 31, 1, 0);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "an RGBA16 frame that is too short is refused");
    n = make_texture(block, 5, 2, 2, 15, 1, 0);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "an I8 frame that is too short is refused");
    n = make_texture(block, 6, 2, 2, 64, 1, 0);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "a format that is not known is refused");

    /* damaged packs */
    Test_Check(inst_world_texture_shape(block, 4, &t) == -1, "a block too small for a pack is refused");
    memset(block, 0, 64);
    Test_Check(inst_world_texture_shape(block, 64, &t) == -1, "a pack of no sections is refused");
    n = make_texture(block, 0, 3, 3, 64, 1, 1);
    put32(block, 1);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "a pack of one section is refused");
    n = make_texture(block, 0, 3, 3, 64, 1, 1);
    put32(block + 4, 4);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "a section that starts inside the table is refused");
    n = make_texture(block, 0, 3, 3, 64, 1, 1);
    put32(block + 8, 0x7fffff);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "a section that ends past the block is refused");
    n = make_texture(block, 0, 3, 3, 64, 1, 1);
    put32(block + 8, 4 * 5 - 1);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "a section that runs backwards is refused");
    n = make_texture(block, 0, 3, 3, 64, 1, 1);
    put32(block + 4 + 4, 4 * 5 + 2); /* the info section is two bytes */
    put32(block + 4 + 8, 4 * 5 + 2);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "an info section under four bytes is refused");

    /* a world with no root table, and one with too few groups */
    InstWorldAudit audit;
    Test_Check(inst_world_audit(block, 4, &audit) == -1 && !audit.textures, "a world too small is refused");
    uint8_t few[256] = {0};
    put32(few, 17);
    for (unsigned i = 0; i <= 18; ++i)
        put32(few + 4 + 4 * i, 4 * 20);
    Test_Check(inst_world_audit(few, sizeof few, &audit) == -1 || audit.textures == 0, "a world of empty groups has no textures");
    uint8_t one[256] = {0};
    put32(one, 3);
    Test_Check(inst_world_audit(one, sizeof one, &audit) == -1, "a world with fewer than 17 groups is refused");
}

/**
 * Reads the world slice of a real USA ROM and counts the textures and sprites that read cleanly.
 *
 * @param argc One when no ROM path is given.
 * @param argv The path of a big endian USA ROM, or empty to use RAGE_TEST_ROM.
 * @return 0 when every check holds, 77 when no ROM is available.
 */
int main(int argc, char **argv) {
    synthetic();
    const char *path = argc > 1 && argv[1][0] ? argv[1] : getenv("RAGE_TEST_ROM");
    if (!path || !path[0]) {
        puts("world: no ROM given, the real ROM checks are skipped");
        return SKIPPED;
    }
    FILE *f = fopen(path, "rb");
    Test_Check(f != NULL, "open the ROM");
    Test_Check(!fseek(f, 0, SEEK_END), "seek");
    long size = ftell(f);
    Test_Check(size == 8 * 1024 * 1024 && !fseek(f, 0, SEEK_SET), "an 8 MiB ROM");
    uint8_t *rom = malloc((size_t)size);
    Test_Check(rom && fread(rom, 1, (size_t)size, f) == (size_t)size, "read the ROM");
    fclose(f);
    InstWorldAudit audit;
    Test_Check(inst_world_audit(rom + 0x50f768, 0x7a0ae8 - 0x50f768, &audit) == 0, "the world slice has its groups");
    printf("world: %zu textures (%zu empty, %zu read), %zu frames, %zu palettes, formats", audit.textures,
           audit.textures_empty, audit.textures_read, audit.frames, audit.palettes);
    for (unsigned i = 0; i < INST_WORLD_FORMATS; ++i)
        printf(" %u:%zu", i, audit.formats[i]);
    printf(", %zu sprites (%zu read), %zu sprite frames\n", audit.sprites, audit.sprites_read, audit.sprite_frames);
    Test_Check(audit.textures == 507 && audit.textures_read + audit.textures_empty == 507, "all 507 world textures read");
    Test_Check(audit.sprites == 69 && audit.sprites_read == 69, "all 69 sprites decode");
    free(rom);
    return 0;
}
