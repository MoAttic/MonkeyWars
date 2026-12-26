/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile input for the archive texture and title readers, the world texture and sprite exporters
 * and the level exporter. The exporters get a writer that only records, so the folders they make
 * are the only thing they leave. */
#include "../test_text.h"
#include "fixtures.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_level.h"
#include "packaging/native/inst_title.h"
#include "packaging/native/inst_world.h"

#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>

#define STAGE "packaging_asset_edges_stage"

static size_t g_writes, g_fail_at;
static char g_last[4096];

static int record(const char *path, const uint8_t *bytes, size_t size) {
    Test_Check(path && (bytes || !size), "a writer gets a path and bytes");
    if (++g_writes == g_fail_at) {
        errno = ENOSPC;
        return -1;
    }
    Test_Text(g_last, sizeof g_last, "%s", path);
    return 0;
}

static void reset(size_t fail_at) {
    g_writes = 0;
    g_fail_at = fail_at;
    g_last[0] = 0;
}

/* ---- menu archive ---- */

enum { ARCHIVE = 0x200000, TABLE = 128, IMAGES = 256, ROM_BYTES = ARCHIVE + IMAGES + 512 };

/* One record of 17x16 at 8 bits (rows of 24 bytes) with a two colour palette after the image. */
static void archive_record(uint8_t *rom) {
    uint8_t *header = rom + ARCHIVE;
    memset(header, 0, ROM_BYTES - ARCHIVE);
    put32(header, TABLE);
    put32(header + 4, TABLE + 28);
    put32(header + 64, IMAGES);
    uint8_t *r = header + TABLE;
    r[9] = 8;
    r[11] = 17;
    r[13] = 16;
    r[15] = 2;
    put32(r + 24, 24 * 16);
    header[IMAGES + 24 * 16] = 0xFF;
    header[IMAGES + 24 * 16 + 1] = 0xFF;
}

static void archive_textures(void) {
    uint8_t *rom = calloc(ROM_BYTES, 1);
    Test_Check(rom != NULL, "memory for a ROM");
    archive_record(rom);
    uint32_t w = 0, h = 0;
    uint8_t *rgba = inst_images_archive_texture(rom, ROM_BYTES, 0, &w, &h);
    Test_Check(rgba && w == 17 && h == 16 && rgba[0] == 255 && rgba[3] == 255, "an odd width");
    free(rgba);
    int tw = 0, th = 0;
    rgba = inst_title_decode(rom, ROM_BYTES, &tw, &th);
    Test_Check(rgba && tw == 17 && th == 16, "the title reads the same record");
    free(rgba);

    const size_t sizes[] = {0, 1, ARCHIVE, ARCHIVE + 67, ARCHIVE + 68};
    for (size_t i = 0; i < 5; ++i) {
        Test_Check(!inst_images_archive_texture(rom, sizes[i], 0, &w, &h), "a cut ROM");
        Test_Check(!inst_title_decode(rom, sizes[i], &tw, &th), "a cut ROM");
    }
    const size_t index[] = {1, SIZE_MAX / 28, SIZE_MAX};
    for (size_t i = 0; i < 3; ++i)
        Test_Check(!inst_images_archive_texture(rom, ROM_BYTES, index[i], &w, &h), "no record");

    const struct {
        size_t at;
        unsigned bytes;
        uint32_t value;
    } bad[] = {
        {0, 4, UINT32_MAX},      {64, 4, UINT32_MAX},         {64, 4, ROM_BYTES},
        {TABLE + 8, 2, 16},      {TABLE + 10, 2, 0},          {TABLE + 10, 2, 15},
        {TABLE + 10, 2, 0x8000}, {TABLE + 10, 2, 1025},       {TABLE + 12, 2, 0},
        {TABLE + 12, 2, 0xFFFF}, {TABLE + 12, 2, 1025},       {TABLE + 14, 2, 0},
        {TABLE + 14, 2, 257},    {TABLE + 14, 2, 0xFFFF},     {TABLE + 20, 4, UINT32_MAX},
        {TABLE + 24, 4, 511},    {TABLE + 24, 4, UINT32_MAX},
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        archive_record(rom);
        for (unsigned k = 0; k < bad[i].bytes; ++k)
            rom[ARCHIVE + bad[i].at + k] = (uint8_t)(bad[i].value >> (8 * (bad[i].bytes - 1 - k)));
        Test_Check(!inst_images_archive_texture(rom, ROM_BYTES, 0, &w, &h), "a damaged record");
        Test_Check(!inst_title_decode(rom, ROM_BYTES, &tw, &th), "a damaged record");
    }
    archive_record(rom);
    rom[ARCHIVE + IMAGES] = 2;
    Test_Check(!inst_images_archive_texture(rom, ROM_BYTES, 0, &w, &h), "a pixel past the palette");
    free(rom);
}

/* ---- world textures and sprites ---- */

static Bytes ci8_texture(unsigned palettes) {
    Bytes sections[3] = {0};
    bytes_add(&sections[0], NULL, 4);
    Bytes frame = {0}, palette = {0};
    add8(&frame, 0);
    sections[1] = pack_take(&frame, 1);
    add16(&palette, 0xF801u);
    if (palettes)
        sections[2] = pack_take(&palette, 1);
    free(palette.data);
    return pack_take(sections, 3);
}

static void world_textures(void) {
    Bytes texture = ci8_texture(1);
    Bytes textures = pack_take(&texture, 1);
    Bytes world = world_of(NULL, &textures, NULL);
    size_t written = 0;
    reset(0);
    Test_Check(inst_images_export(STAGE, world.data, world.size, record, &written) == 0 &&
                   written == INST_WORLD_COLOUR_MODES && g_writes == written + 1,
               "a 1x1 texture in every colour mode, then the index");
    for (size_t fail = 1; fail <= INST_WORLD_COLOUR_MODES + 1; ++fail) {
        reset(fail);
        errno = 0;
        Test_Check(inst_images_export(STAGE, world.data, world.size, record, NULL) == -1 &&
                       errno == ENOSPC,
                   "a full disk stops the export");
    }
    reset(0);
    for (size_t n = 0; n < world.size; ++n) {
        uint8_t *copy = exact_copy(world.data, n);
        Test_Check(inst_images_export(STAGE, copy, n, record, &written) == -1, "a cut world");
        free(copy);
    }
    errno = 0;
    Test_Check(inst_images_export(NULL, world.data, world.size, record, NULL) == -1 &&
                   errno == EINVAL,
               "no stage");
    Test_Check(inst_images_export(STAGE, NULL, world.size, record, NULL) == -1, "no world");
    Test_Check(inst_images_export(STAGE, world.data, world.size, NULL, NULL) == -1, "no writer");
    static char deep[5000];
    memset(deep, 'a', sizeof deep - 1);
    errno = 0;
    Test_Check(inst_images_export(deep, world.data, world.size, record, NULL) == -1 &&
                   errno == ENAMETOOLONG,
               "a stage path with no room");
    free(world.data);
    free(textures.data);

    texture = ci8_texture(0);
    textures = pack_take(&texture, 1);
    world = world_of(NULL, &textures, NULL);
    errno = 0;
    Test_Check(inst_images_export(STAGE, world.data, world.size, record, NULL) == -1 &&
                   errno == EILSEQ,
               "a paletted texture with no palette");
    free(world.data);
    free(textures.data);

    char name[48];
    Test_Check(inst_images_name(name, sizeof name, UINT64_MAX, 0) == 0, "the widest keys");
    Test_Check(inst_images_name(name, 37, 0, 0) == -1 && inst_images_name(NULL, 0, 0, 0) == -1,
               "no room for a name");
    Test_Check(inst_images_sprite_path(name, sizeof name, SIZE_MAX, 0, SIZE_MAX) == -1,
               "no room for the widest sprite path");
    Test_Check(inst_images_sprite_path(name, sizeof name, 0, 103, 3) == 0 &&
                   strstr(name, "whoosh_03.png") != NULL,
               "the whoosh has its own name");
}

/* A bundle of 1x1 opacity frames under the given id. */
static Bytes sprite_of(unsigned id, unsigned frames) {
    Bytes b = {0};
    add16(&b, frames);
    add16(&b, id);
    add32(&b, 0);
    const size_t frame_bytes = 8 + 8 + 8; /* grid, tile header, 16x1 opacity */
    for (unsigned f = 0; f < frames; ++f) {
        add32(&b, (uint32_t)(8 + 8 * frames + f * frame_bytes));
        add8(&b, 1);
        bytes_add(&b, NULL, 3);
    }
    for (unsigned f = 0; f < frames; ++f) {
        add16(&b, 1);
        add16(&b, 1);
        add16(&b, 1);
        add16(&b, 1);
        add32(&b, 16);
        add32(&b, 1);
        add8(&b, 0xF0);
        bytes_add(&b, NULL, 7);
    }
    return b;
}

static Bytes sprite_world(Bytes sprite) {
    Bytes sprites = pack_take(&sprite, 1);
    Bytes world = world_of(NULL, NULL, &sprites);
    free(sprites.data);
    return world;
}

static void world_sprites(void) {
    size_t written = 0;
    Bytes world = sprite_world(sprite_of(5, 3));
    reset(0);
    Test_Check(inst_images_export_sprites(STAGE, world.data, world.size, record, &written) == 0 &&
                   written == 3 && strstr(g_last, "/0000/f02.png") != NULL,
               "three frames");
    reset(2);
    Test_Check(inst_images_export_sprites(STAGE, world.data, world.size, record, NULL) == -1 &&
                   g_writes == 2,
               "a failed write stops");
    reset(0);
    errno = 0;
    Test_Check(inst_images_export_whoosh(STAGE, world.data, world.size, record, &written) == -1 &&
                   errno == EILSEQ && !written,
               "no whoosh among them");
    for (size_t n = 0; n < world.size; ++n) {
        uint8_t *copy = exact_copy(world.data, n);
        (void)inst_images_export_sprites(STAGE, copy, n, record, NULL);
        free(copy);
    }
    errno = 0;
    Test_Check(inst_images_export_sprites(STAGE, NULL, 0, record, NULL) == -1 && errno == EINVAL,
               "no world");
    Test_Check(inst_images_export_whoosh(STAGE, world.data, world.size, NULL, NULL) == -1,
               "no writer");
    free(world.data);

    world = sprite_world(sprite_of(103, 12));
    reset(0);
    Test_Check(inst_images_export_whoosh(STAGE, world.data, world.size, record, &written) == 0 &&
                   written == 12,
               "the whoosh");
    Test_Check(inst_images_export_sprites(STAGE, world.data, world.size, record, &written) == 0 &&
                   !written,
               "which the sprite export leaves alone");
    reset(12);
    Test_Check(inst_images_export_whoosh(STAGE, world.data, world.size, record, NULL) == -1,
               "its last write fails");
    free(world.data);

    world = sprite_world(sprite_of(103, 11));
    reset(0);
    errno = 0;
    Test_Check(inst_images_export_whoosh(STAGE, world.data, world.size, record, &written) == -1 &&
                   errno == EILSEQ && !g_writes,
               "a whoosh of 11 frames");
    free(world.data);

    Bytes junk = {0};
    bytes_add(&junk, "junk", 4);
    world = sprite_world(junk);
    errno = 0;
    Test_Check(inst_images_export_sprites(STAGE, world.data, world.size, record, NULL) == -1 &&
                   errno == EILSEQ,
               "a bundle that does not read");
    free(world.data);
}

/* ---- levels ---- */

static void add_le32(Bytes *b, uint32_t v) {
    for (unsigned k = 0; k < 4; ++k)
        add8(b, v >> (8 * k));
}

/* A native little endian directory of empty 8 byte sections. */
static Bytes native_pack(uint32_t count) {
    Bytes b = {0};
    const uint32_t header = 4 * (count + 2), start = (header + 7) / 8 * 8;
    add_le32(&b, count);
    for (uint32_t i = 0; i < count; ++i)
        add_le32(&b, start + 8 * i);
    add_le32(&b, start + 8 * count);
    bytes_add(&b, NULL, start - header + 8 * (size_t)count);
    return b;
}

static void levels(void) {
    Test_Check(inst_level_section_name(0) &&
                   inst_level_section_name(INST_CART_LEVEL_SECTIONS - 1) &&
                   !inst_level_section_name(INST_CART_LEVEL_SECTIONS) &&
                   !inst_level_section_name(SIZE_MAX),
               "section names");
    Test_Check(inst_level_root_name(0) && inst_level_root_name(INST_CART_ROOT_GROUPS - 1) &&
                   !inst_level_root_name(INST_CART_ROOT_GROUPS) && !inst_level_root_name(SIZE_MAX),
               "root names");

    Bytes pack = native_pack(INST_CART_LEVEL_SECTIONS);
    const uint8_t glb[1] = {0};
    reset(0);
    Test_Check(inst_level_write(STAGE, 0, pack.data, pack.size, glb, 1, record) == 0 &&
                   g_writes == INST_CART_LEVEL_SECTIONS + 2,
               "geometry, sections and the index");
    reset(0);
    Test_Check(inst_level_write(STAGE, SIZE_MAX, pack.data, pack.size, NULL, 0, record) == 0 &&
                   g_writes == INST_CART_LEVEL_SECTIONS + 1,
               "the widest id");
    for (size_t fail = 1; fail <= INST_CART_LEVEL_SECTIONS + 2; ++fail) {
        reset(fail);
        Test_Check(inst_level_write(STAGE, 0, pack.data, pack.size, glb, 1, record) == -1 &&
                       g_writes == fail,
                   "the first failed write stops");
    }
    reset(0);
    errno = 0;
    Test_Check(inst_level_write(STAGE, 0, pack.data, pack.size, glb, 0, record) == -1 &&
                   errno == EINVAL,
               "geometry of no length");
    Test_Check(inst_level_write(NULL, 0, pack.data, pack.size, NULL, 0, record) == -1, "no stage");
    Test_Check(inst_level_write(STAGE, 0, NULL, pack.size, NULL, 0, record) == -1, "no pack");
    Test_Check(inst_level_write(STAGE, 0, pack.data, pack.size, NULL, 0, NULL) == -1, "no writer");
    for (size_t n = 0; n < pack.size; ++n) {
        uint8_t *copy = exact_copy(pack.data, n);
        errno = 0;
        Test_Check(inst_level_write(STAGE, 0, copy, n, NULL, 0, record) == -1 && errno == EILSEQ,
                   "a cut pack");
        free(copy);
    }
    /* Each offset word at the far ends of its range. */
    const uint32_t poison[] = {1, 0x7FFFFFFFu, UINT32_MAX};
    for (size_t at = 0; at <= 4 * ((size_t)INST_CART_LEVEL_SECTIONS + 1); at += 4)
        for (size_t i = 0; i < 3; ++i) {
            uint8_t *copy = exact_copy(pack.data, pack.size);
            for (unsigned k = 0; k < 4; ++k)
                copy[at + k] = (uint8_t)(poison[i] >> (8 * k));
            errno = 0;
            Test_Check(inst_level_write(STAGE, 0, copy, pack.size, NULL, 0, record) == -1 &&
                           errno == EILSEQ,
                       "a damaged offset");
            free(copy);
        }

    InstCartWorld world = {0};
    size_t count = 99;
    errno = 0;
    Test_Check(inst_level_write_all(STAGE, &world, record, &count) == -1 && errno == EILSEQ &&
                   !count,
               "no level group");
    errno = 0;
    Test_Check(inst_level_write_roots(STAGE, &world, record) == -1 && errno == EILSEQ,
               "empty root groups");
    Test_Check(inst_level_write_all(STAGE, NULL, record, NULL) == -1, "no world");
    Test_Check(inst_level_write_roots(STAGE, NULL, record) == -1, "no world");
    Test_Check(inst_level_write_all(NULL, &world, record, NULL) == -1, "no stage");
    Test_Check(inst_level_write_roots(STAGE, &world, NULL) == -1, "no writer");

    static char deep[5000];
    memset(deep, 'a', sizeof deep - 1);
    errno = 0;
    Test_Check(inst_level_write(deep, 0, pack.data, pack.size, NULL, 0, record) == -1 &&
                   errno == ENAMETOOLONG,
               "a stage path with no room");
    errno = 0;
    Test_Check(inst_level_write_roots(deep, &world, record) == -1 && errno == ENAMETOOLONG,
               "a stage path with no room");
    free(pack.data);
}

int main(void) {
    Test_Check(!mkdir(STAGE, 0755) || errno == EEXIST, "a staging folder");
    archive_textures();
    world_textures();
    world_sprites();
    levels();
    return 0;
}
