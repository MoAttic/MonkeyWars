/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _POSIX_C_SOURCE 200809L
#include "packaging/native/inst_world.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_sprite.h"
#include "packaging/native/inst_texture_pack.h"
#include "../../../tests/test_check.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(path) _mkdir(path)
#else
#include <sys/stat.h>
#define make_dir(path) mkdir((path), 0755)
#endif

enum { SKIPPED = 77 };

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* A pack of the given sections as the cartridge lays one out: the count, count + 1 offsets from the first word, rounded
 * up to 8 bytes, then the sections back to back. Returns its length. */
static size_t make_pack(uint8_t *out, const uint8_t *const *sections, const size_t *sizes, size_t count) {
    size_t at = (4 * (count + 2) + 7) & ~(size_t)7;
    memset(out, 0, at);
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
    uint8_t info[8] = {(uint8_t)format, 1, (uint8_t)log_w, (uint8_t)log_h, 0xff, 0, 0, 0};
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
    n = make_texture(block, 4, 2, 2, 2048, 1, 0); /* RGBA16: 32x32 whatever the info says */
    Test_Check(inst_world_texture_shape(block, n, &t) == 0 && t.width == 32 && t.height == 32, "an RGBA16 texture reads at 32x32");
    n = make_texture(block, 5, 2, 2, 2048, 1, 0); /* I4: 64x64 whatever the info says */
    Test_Check(inst_world_texture_shape(block, n, &t) == 0 && t.width == 64 && t.height == 64, "an I4 texture reads at 64x64");
    n = make_texture(block, 0, 20, 3, 64, 1, 1); /* the log2 sizes stop at 9: 512 */
    Test_Check(inst_world_texture_shape(block, n, &t) == -1 && t.width == 512, "a size past 512 is clamped and the frame is then too short");

    /* every format with one byte too few */
    n = make_texture(block, 0, 3, 3, 63, 1, 1);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "a CI8 frame that is too short is refused");
    n = make_texture(block, 1, 4, 3, 63, 1, 1);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "a CI4 frame that is too short is refused");
    n = make_texture(block, 2, 2, 2, 63, 1, 0);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "an RGBA32 frame that is too short is refused");
    n = make_texture(block, 4, 2, 2, 2047, 1, 0);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "an RGBA16 frame that is too short is refused");
    n = make_texture(block, 5, 2, 2, 2047, 1, 0);
    Test_Check(inst_world_texture_shape(block, n, &t) == -1, "an I4 frame that is too short is refused");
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
    put32(block + 4 + 4, 24 + 2); /* the info section is two bytes */
    put32(block + 4 + 8, 24 + 2);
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

/* A texture resource of one frame of the given bytes and, when given, one palette of the given bytes. */
static size_t texture_of(uint8_t *out, unsigned format, unsigned log_w, unsigned log_h, const uint8_t *frame,
                         size_t frame_bytes, const uint8_t *palette, size_t palette_bytes) {
    static uint8_t frame_pack[1 << 13], palette_pack[1024];
    const uint8_t info[8] = {(uint8_t)format, 1, (uint8_t)log_w, (uint8_t)log_h, 0, 0, 0, 0};
    const uint8_t *fs[1] = {frame}, *ps[1] = {palette};
    const size_t fz[1] = {frame_bytes}, pz[1] = {palette_bytes};
    const size_t frame_pack_size = make_pack(frame_pack, fs, fz, 1);
    const size_t palette_pack_size = palette ? make_pack(palette_pack, ps, pz, 1) : 0;
    const uint8_t *top[3] = {info, frame_pack, palette_pack};
    const size_t sizes[3] = {sizeof info, frame_pack_size, palette_pack_size};
    return make_pack(out, top, sizes, palette ? 3 : 2);
}

static uint8_t scratch[1 << 14];

/* Every format decodes to the RGBA the RDP samples, once, here. */
static void decode(void) {
    InstWorldImage image;
    uint8_t palette[512] = {0};
    palette[2] = 0xF8, palette[3] = 0x01; /* entry 1: opaque red */
    palette[4] = 0x07, palette[5] = 0xC1; /* entry 2: opaque green */
    const uint8_t ci8[4] = {1, 2, 0, 1};
    size_t n = texture_of(scratch, 0, 1, 1, ci8, sizeof ci8, palette, sizeof palette);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == 0 && image.width == 2 && image.height == 2 &&
                   image.rgba[0] == 255 && image.rgba[3] == 255 && image.rgba[5] == 255 && image.rgba[11] == 0,
               "a CI8 frame reads its colours through the palette");
    free(image.rgba);
    const uint8_t ci4[2] = {0x12, 0x21};
    n = texture_of(scratch, 1, 1, 1, ci4, sizeof ci4, palette, 32);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == 0 && image.rgba[0] == 255 && image.rgba[5] == 255 &&
                   image.rgba[8 + 1] == 255,
               "a CI4 frame reads the high nibble first");
    free(image.rgba);
    uint8_t ia[32] = {0};
    ia[2] = 200, ia[3] = 50;
    const uint8_t ci4_ia[2] = {0x11, 0x11};
    n = texture_of(scratch, 3, 1, 1, ci4_ia, sizeof ci4_ia, ia, sizeof ia);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == 0 && image.rgba[0] == 200 && image.rgba[2] == 200 &&
                   image.rgba[3] == 50,
               "format 3 reads its palette as intensity and alpha");
    free(image.rgba);
    const uint8_t rgba32[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    n = texture_of(scratch, 2, 1, 1, rgba32, sizeof rgba32, NULL, 0);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == 0 && !memcmp(image.rgba, rgba32, 16),
               "an RGBA32 frame keeps its bytes");
    free(image.rgba);
    /* format 4 is RGBA16 32x32 as TMEM holds it: texel (0, 1) sits at byte 64 ^ 4 */
    static uint8_t rgba16[2048];
    rgba16[0] = 0xF8, rgba16[1] = 0x01;
    rgba16[68] = 0x07, rgba16[69] = 0xC1;
    n = texture_of(scratch, 4, 2, 2, rgba16, sizeof rgba16, NULL, 0);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == 0 && image.width == 32 && image.height == 32 &&
                   image.rgba[0] == 255 && image.rgba[3] == 255 && image.rgba[32 * 4 + 1] == 255,
               "an RGBA16 frame reads at 32x32 with its odd rows unswapped");
    free(image.rgba);
    /* format 5 is I4 64x64 as TMEM holds it: texel (0, 1) sits at byte 32 ^ 4 */
    static uint8_t i4[2048];
    i4[0] = 0x1F;
    i4[36] = 0xA0;
    n = texture_of(scratch, 5, 2, 2, i4, sizeof i4, NULL, 0);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == 0 && image.width == 64 && image.height == 64 &&
                   image.rgba[0] == 0x11 && image.rgba[3] == 0x11 && image.rgba[4] == 0xFF && image.rgba[64 * 4] == 0xAA,
               "an I4 frame reads at 64x64, the high nibble first, with its odd rows unswapped");
    free(image.rgba);
    /* refusals */
    n = texture_of(scratch, 1, 1, 1, ci4, sizeof ci4, NULL, 0);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == -1 && !image.rgba, "a paletted frame with no palette is refused");
    const uint8_t ci4_far[2] = {0x1F, 0x11};
    n = texture_of(scratch, 1, 1, 1, ci4_far, sizeof ci4_far, palette, 30);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == 0 && image.rgba[0] == 255 && image.rgba[3] == 255 &&
                   !image.rgba[4] && !image.rgba[7],
               "an index past a short palette reads transparent black");
    free(image.rgba);
    n = texture_of(scratch, 1, 1, 1, ci4, sizeof ci4, palette, 1);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == -1, "a palette of no colour is refused");
    n = texture_of(scratch, 2, 1, 1, rgba32, 15, NULL, 0);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == -1, "a frame shorter than its size is refused");
    n = texture_of(scratch, 2, 1, 1, rgba32, sizeof rgba32, NULL, 0);
    Test_Check(inst_world_texture_rgba(scratch, n, 1, 0, &image) == -1, "a frame that does not exist is refused");
    n = texture_of(scratch, 6, 1, 1, rgba32, sizeof rgba32, NULL, 0);
    Test_Check(inst_world_texture_rgba(scratch, n, 0, 0, &image) == -1, "a format the game does not have is refused");
}

/* The keys the runtime finds a PNG by, and the colour modes the game applies to palettes. */
static void keys(void) {
    const uint8_t frame[4] = {1, 2, 3, 4}, info[4] = {0, 9, 1, 1};
    uint8_t palette[32] = {0};
    size_t n = texture_of(scratch, 0, 1, 1, frame, sizeof frame, palette, sizeof palette);
    uint64_t key = 0;
    Test_Check(inst_world_texture_frame_key(scratch, n, 0, &key) == 0 && key == inst_world_frame_key(info, frame, sizeof frame),
               "a frame's key covers the format, the log2 sizes and its bytes, and not info byte 1");
    const uint8_t other[4] = {1, 2, 3, 5};
    Test_Check(key != inst_world_frame_key(info, other, sizeof other), "another frame has another key");
    /* only the bytes the game reads are keyed: a rebuilt block's open last section runs on past them */
    uint8_t longer[64] = {1, 2, 3, 4, 0xEE, 0xEE};
    Test_Check(inst_world_frame_bytes(info) == 4 && key == inst_world_frame_key(info, longer, sizeof longer),
               "a frame's key stops at the bytes its texels take");
    uint8_t colours[600] = {0};
    colours[2] = 0xF8;
    colours[40] = 0xEE;
    Test_Check(inst_world_palette_key(colours, 32) == inst_world_palette_key(colours, sizeof colours) &&
                   inst_world_palette_key(colours, 400) == inst_world_palette_key(colours, 512) &&
                   inst_world_palette_key(colours, 30) != inst_world_palette_key(colours, 32),
               "a palette's key covers its first 16 colours whatever follows them");
    Test_Check(inst_world_texture_frame_key(scratch, n, 1, &key) == -1, "a frame that does not exist has no key");
    const uint8_t *bytes;
    size_t length;
    Test_Check(inst_world_texture_palette(scratch, n, 0, &bytes, &length) == 0 && length == sizeof palette,
               "a palette's bytes are given as the game holds them");
    /* 0xF801 is opaque red: mode 1 swaps red and green, 2 puts red in green, 3 green in red, 4 is the game's grey */
    Test_Check(inst_world_recolour(0, 0xF801u) == 0xF801u && inst_world_recolour(1, 0xF801u) == 0x07C1u &&
                   inst_world_recolour(2, 0xF801u) == 0xFFC1u && inst_world_recolour(3, 0xF801u) == 0x0001u &&
                   inst_world_recolour(4, 0xF801u) == (0xF8u / 12u | 1u),
               "the colour modes are the game's");
}

static InstWorldFile frame_png(unsigned width, unsigned height, const uint8_t *extra, size_t extra_size, unsigned seed,
                               int white) {
    InstPng image = {.width = width, .height = height, .depth = 8, .type = INST_PNG_RGBA, .stride = 4 * (size_t)width};
    image.rows = malloc(image.stride * height);
    for (size_t i = 0; i < (size_t)width * height; ++i) {
        unsigned v = (unsigned)(i * 7 + seed) % 5;
        image.rows[4 * i] = white || v & 1 ? 255 : 0;
        image.rows[4 * i + 1] = white || v & 2 ? 255 : 0;
        image.rows[4 * i + 2] = white || v == 4 ? 255 : 0;
        image.rows[4 * i + 3] = (uint8_t)(17 * ((i + seed) % 16));
    }
    image.extra = (uint8_t *)(uintptr_t)extra;
    image.extra_size = extra_size;
    InstWorldFile file;
    Test_Check(inst_png_write(&image, &file.data, &file.size) == 0, "write a frame PNG");
    free(image.rows);
    return file;
}

static void sprites(void) {
    /* two frames, one colour and one opacity only, in sizes that tile unevenly: 12 wide becomes one tile of 16, 70 by 40
     * is three columns (32, 32, 16) and two rows (32, 8) */
    uint8_t tags[2] = {0, 1};
    InstWorldFile files[2] = {frame_png(12, 8, NULL, 0, 1, 0), frame_png(70, 40, NULL, 0, 3, 1)};
    InstWorldSpriteFiles set = {.id = 0x0abc, .frames = 2, .tags = tags, .file = files};
    uint8_t *bundle;
    size_t size;
    Test_Check(inst_world_sprite_import(&set, &bundle, &size) == 0, "a sprite bundle from two frames");
    Test_Check(bundle[0] == 0 && bundle[1] == 2 && bundle[2] == 0x0a && bundle[3] == 0xbc && !bundle[4] && !bundle[7],
               "the header holds the frame count and the id");
    Test_Check(bundle[12] == 1 || bundle[12] == 0, "an entry carries its tag");
    InstWorldSpriteFiles back;
    Test_Check(inst_world_sprite_export(bundle, size, &back) == 0 && back.id == 0x0abc && back.frames == 2 &&
                   back.tags[0] == 0 && back.tags[1] == 1,
               "the bundle exports again");
    Test_Check(back.file[0].size == files[0].size && !memcmp(back.file[0].data, files[0].data, files[0].size) &&
                   back.file[1].size == files[1].size && !memcmp(back.file[1].data, files[1].data, files[1].size),
               "with the very frames it was made from");
    uint8_t *second;
    size_t second_size;
    Test_Check(inst_world_sprite_import(&back, &second, &second_size) == 0 && second_size == size && !memcmp(second, bundle, size),
               "and builds the same bundle");
    free(second);
    inst_world_sprite_files_free(&back);
    Test_Check(!back.file && !back.tags && !back.frames, "the files are released");

    /* the low colour bits and the padding of the tiles ride in the private chunk */
    unsigned width = 12, height = 8;
    size_t pad_pixels = 4 * height; /* 16 columns for 12 */
    size_t extra_size = 4 + 4 * 2 + pad_pixels * 3;
    uint8_t *extra = calloc(extra_size, 1);
    put32(extra, 2);
    put32(extra + 4, 5);
    put32(extra + 8, 40);
    extra[12 + 3] = 0x12; /* a padding pixel of colour 0x1234 and opacity 7 */
    extra[12 + 4] = 0x34;
    extra[12 + 5] = 7;
    InstWorldFile rich = frame_png(width, height, extra, extra_size, 2, 0);
    InstWorldSpriteFiles one = {.id = 1, .frames = 1, .tags = tags, .file = &rich};
    uint8_t *b2;
    size_t b2_size;
    Test_Check(inst_world_sprite_import(&one, &b2, &b2_size) == 0, "a frame with zero low bits and padding");
    InstWorldSpriteFiles again_set;
    Test_Check(inst_world_sprite_export(b2, b2_size, &again_set) == 0, "exports again");
    InstPng got;
    Test_Check(inst_png_read(again_set.file[0].data, again_set.file[0].size, &got) == 0 && got.extra_size == extra_size &&
                   !memcmp(got.extra, extra, extra_size),
               "with the same private chunk");
    inst_png_free(&got);
    inst_world_sprite_files_free(&again_set);
    free(b2);
    free(rich.data);
    free(extra);

    /* frames that do not fit are refused */
    uint8_t one_tag[1] = {0}, bad_tag[1] = {2};
    InstWorldSpriteFiles bad = {.id = 1, .frames = 1, .tags = one_tag, .file = files};
    bad.tags = bad_tag;
    Test_Check(inst_world_sprite_import(&bad, &b2, &b2_size) == -1 && !b2, "a tag past 1 is refused");
    bad = set;
    bad.frames = 0;
    Test_Check(inst_world_sprite_import(&bad, &b2, &b2_size) == -1, "no frames is refused");
    bad = set;
    bad.frames = 5000;
    Test_Check(inst_world_sprite_import(&bad, &b2, &b2_size) == -1, "more frames than a bundle holds is refused");
    bad = set;
    bad.file = NULL;
    Test_Check(inst_world_sprite_import(&bad, &b2, &b2_size) == -1, "no files is refused");
    bad = set;
    bad.tags = NULL;
    Test_Check(inst_world_sprite_import(&bad, &b2, &b2_size) == -1, "no tags is refused");
    InstWorldFile broken[1] = {{(uint8_t *)"not a png", 9}};
    bad = set;
    bad.frames = 1;
    bad.file = broken;
    Test_Check(inst_world_sprite_import(&bad, &b2, &b2_size) == -1, "a frame that is no PNG is refused");
    InstPng gray = {.width = 4, .height = 4, .depth = 8, .type = INST_PNG_GRAY, .stride = 4};
    uint8_t gray_rows[16] = {0};
    gray.rows = gray_rows;
    InstWorldFile gray_file;
    Test_Check(inst_png_write(&gray, &gray_file.data, &gray_file.size) == 0, "a gray PNG");
    bad.file = &gray_file;
    Test_Check(inst_world_sprite_import(&bad, &b2, &b2_size) == -1, "a gray frame is refused");
    free(gray_file.data);
    InstPng wide = {.width = 2100, .height = 1, .depth = 8, .type = INST_PNG_RGBA, .stride = 8400};
    uint8_t *wide_rows = calloc(8400, 1);
    wide.rows = wide_rows;
    InstWorldFile wide_file;
    Test_Check(inst_png_write(&wide, &wide_file.data, &wide_file.size) == 0, "a wide PNG");
    bad.file = &wide_file;
    Test_Check(inst_world_sprite_import(&bad, &b2, &b2_size) == -1, "a frame wider than 64 tiles is refused");
    free(wide_file.data);
    free(wide_rows);
    /* private chunks that do not fit the frame */
    uint8_t chunk_short[2] = {0, 0}, chunk_count[8] = {0, 0, 0, 9}, chunk_index[8] = {0, 0, 0, 1, 0, 0, 0xff, 0xff},
            chunk_tail[8] = {0, 0, 0, 0, 1, 2, 3, 4}, chunk_zero_opacity[8] = {0, 0, 0, 1, 0, 0, 0, 0};
    struct {
        const uint8_t *bytes;
        size_t size;
        unsigned tag;
        const char *what;
    } chunks[] = {
        {chunk_short, 2, 0, "a private chunk under 4 bytes is refused"},
        {chunk_count, 8, 0, "a count of zero bits past the chunk is refused"},
        {chunk_index, 8, 0, "a zero bit past the picture is refused"},
        {chunk_tail, 8, 0, "padding of the wrong length is refused"},
        {chunk_zero_opacity, 8, 1, "zero bits in an opacity only frame are refused"},
    };
    for (size_t i = 0; i < sizeof chunks / sizeof *chunks; ++i) {
        InstWorldFile odd = frame_png(4, 4, chunks[i].bytes, chunks[i].size, 1, 0);
        uint8_t tag[1] = {(uint8_t)chunks[i].tag};
        InstWorldSpriteFiles odd_set = {.id = 1, .frames = 1, .tags = tag, .file = &odd};
        Test_Check(inst_world_sprite_import(&odd_set, &b2, &b2_size) == -1, chunks[i].what);
        free(odd.data);
    }
    /* an RGB frame is read as opaque, and a frame of alpha past 255 / 17 rounds to 15 */
    InstPng rgb = {.width = 3, .height = 2, .depth = 8, .type = INST_PNG_RGB, .stride = 9};
    uint8_t rgb_rows[18] = {255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 8, 8, 8};
    rgb.rows = rgb_rows;
    InstWorldFile rgb_file;
    Test_Check(inst_png_write(&rgb, &rgb_file.data, &rgb_file.size) == 0, "an RGB PNG");
    InstWorldSpriteFiles rgb_set = {.id = 2, .frames = 1, .tags = one_tag, .file = &rgb_file};
    Test_Check(inst_world_sprite_import(&rgb_set, &b2, &b2_size) == 0, "an RGB frame is read");
    free(b2);
    free(rgb_file.data);

    /* bundles that are not laid out as the tool lays them out are not exported */
    InstWorldSpriteFiles none;
    Test_Check(inst_world_sprite_export(bundle, 4, &none) == -1 && !none.file, "a bundle too small is not exported");
    uint8_t copy[8192];
    Test_Check(size <= sizeof copy, "room for the copy");
    memcpy(copy, bundle, size);
    copy[7] = 1;
    Test_Check(inst_world_sprite_export(copy, size, &none) == -1, "a header with the last word set is not exported");
    memcpy(copy, bundle, size);
    copy[1] = 0;
    Test_Check(inst_world_sprite_export(copy, size, &none) == -1, "a bundle of no frames is not exported");
    memcpy(copy, bundle, size);
    copy[0] = 0x20;
    Test_Check(inst_world_sprite_export(copy, size, &none) == -1, "a bundle of too many frames is not exported");
    memcpy(copy, bundle, size);
    copy[8 + 4] = 2;
    Test_Check(inst_world_sprite_export(copy, size, &none) == -1, "a frame of a tag past 1 is not exported");
    memcpy(copy, bundle, size);
    copy[8 + 5] = 1;
    Test_Check(inst_world_sprite_export(copy, size, &none) == -1, "an entry with a stray byte is not exported");
    memcpy(copy, bundle, size);
    put32(copy + 8, 4000);
    Test_Check(inst_world_sprite_export(copy, size, &none) == -1, "a grid that is not where the last ended is not exported");
    Test_Check(inst_world_sprite_export(bundle, size - 1, &none) == -1, "a bundle cut short is not exported");
    memcpy(copy, bundle, size);
    copy[size] = 0;
    Test_Check(inst_world_sprite_export(copy, size + 1, &none) == -1, "a bundle with bytes after the last grid is not exported");
    inst_world_sprite_files_free(&none);
    free(bundle);
    free(files[0].data);
    free(files[1].data);
}

/* Every sprite of a real ROM through its files and back. */
static void real_sprites(const uint8_t *world, size_t size, size_t count) {
    size_t exact = 0, frames = 0, bad = 0, sprite_alpha_frames = 0;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *owned;
        const uint8_t *bundle;
        size_t bundle_size;
        Test_Check(inst_world_sprite_block(world, size, i, &owned, &bundle, &bundle_size) == 0, "a sprite bundle");
        InstWorldSpriteFiles files;
        if (inst_world_sprite_export(bundle, bundle_size, &files)) {
            bad++;
            free(owned);
            continue;
        }
        frames += files.frames;
        if (i == 3 || i == 2) {
            /* Entry 3 has 12 frames, the one Artist calls S03. The only sprite of 11 frames is entry 2, where Artist's note
             * says S04. Every frame is an RGBA PNG whose alpha takes more than one value. */
            Test_Check(files.frames == (i == 3 ? 12u : 11u), "entry 3 has 12 frames and entry 2 has 11");
            for (size_t f = 0; f < files.frames; ++f) {
                InstPng frame;
                Test_Check(inst_png_read(files.file[f].data, files.file[f].size, &frame) == 0 && frame.type == INST_PNG_RGBA,
                           "a frame of the sprite is an RGBA PNG");
                int low = 255, high = 0;
                for (size_t p = 0; p < (size_t)frame.width * frame.height; ++p) {
                    int alpha = frame.rows[4 * p + 3];
                    low = alpha < low ? alpha : low;
                    high = alpha > high ? alpha : high;
                }
                Test_Check(high > low, "the alpha of every frame takes more than one value");
                inst_png_free(&frame);
            }
            sprite_alpha_frames += files.frames;
        }
        uint8_t *back;
        size_t back_size;
        if (inst_world_sprite_import(&files, &back, &back_size) == 0 && back_size == bundle_size &&
            !memcmp(back, bundle, bundle_size))
            exact++;
        else
            printf("world: sprite %zu does not come back\n", i);
        free(back);
        inst_world_sprite_files_free(&files);
        free(owned);
    }
    printf("world: %zu sprites of %zu frames through their PNG files and back exactly, %zu not exported\n", exact, frames, bad);
    fflush(stdout);
    Test_Check(exact == count && !bad && frames == 298, "all 69 sprites and 298 frames come back byte for byte");
    Test_Check(sprite_alpha_frames == 23, "the 12 frames of entry 3 and the 11 of entry 2 were checked for alpha");
}

/* Every texture of a real ROM decodes to RGBA in each of its frames and palettes. */
static void real_textures(const uint8_t *world, size_t size, size_t count) {
    size_t decoded = 0, images = 0, empty = 0, formats[6] = {0};
    for (size_t i = 0; i < count; ++i) {
        uint8_t *owned;
        const uint8_t *block;
        size_t block_size;
        InstWorldTexture shape;
        if (inst_world_texture_block(world, size, i, &owned, &block, &block_size)) {
            empty++;
            continue;
        }
        int bad = inst_world_texture_shape(block, block_size, &shape);
        const size_t palettes = !bad && inst_world_paletted(shape.format) ? shape.palettes : 1;
        for (size_t f = 0; !bad && f < shape.frames; ++f)
            for (size_t p = 0; !bad && p < palettes; ++p) {
                InstWorldImage image;
                bad = inst_world_texture_rgba(block, block_size, f, p, &image);
                free(image.rgba);
                images += !bad;
            }
        if (!bad) {
            decoded++;
            formats[shape.format]++;
            const uint8_t *colours;
            size_t colour_bytes;
            if (shape.format == 0 && !inst_world_texture_palette(block, block_size, 0, &colours, &colour_bytes) &&
                colour_bytes < 512) /* a CI8 texture whose palette holds fewer than 256 colours */
                printf("world: texture %zu is CI8 %ux%u, %zu frames, %zu palettes of %zu colours\n", i, shape.width,
                       shape.height, shape.frames, shape.palettes, colour_bytes / 2);
        } else {
            printf("world: texture %zu does not decode\n", i);
        }
        free(owned);
    }
    printf("world: %zu textures decode to %zu RGBA images, %zu empty, by format %zu %zu %zu %zu %zu %zu\n", decoded, images,
           empty, formats[0], formats[1], formats[2], formats[3], formats[4], formats[5]);
    fflush(stdout);
    Test_Check(decoded + empty == count, "every world texture decodes in every frame and palette");
}

/* Writes a 2 by 2 RGBA picture as a PNG file. */
static void write_picture(const char *path, const uint8_t rgba[16]) {
    InstPng png = {.width = 2, .height = 2, .depth = 8, .type = INST_PNG_RGBA, .stride = 8, .rows = (uint8_t *)(uintptr_t)rgba};
    uint8_t *bytes = NULL;
    size_t size = 0;
    Test_Check(!inst_png_write(&png, &bytes, &size), "encode a picture");
    FILE *f = fopen(path, "wb");
    Test_Check(f && fwrite(bytes, 1, size, f) == size && !fclose(f), "write a picture");
    free(bytes);
}

/* The world texture PNG reader (inst_texture_pack.h): a frame found by its key, a palette by its key within the same
 * entry, the palette's colour mode applied to the colours, and nothing for what the index does not hold. */
static void pack_reader(void) {
    const char *top = "texture_pack_work";
    char path[256];
    snprintf(path, sizeof path, "%s/textures", top);
    (void)make_dir(top);
    (void)make_dir(path);
    snprintf(path, sizeof path, "%s/textures/world", top);
    (void)make_dir(path);
    snprintf(path, sizeof path, "%s/textures/world/0003", top);
    (void)make_dir(path);
    snprintf(path, sizeof path, "%s/textures/world/0009", top);
    (void)make_dir(path);
    /* entry 3: one CI4 frame in two palettes. Entry 9: an RGBA32 frame, and a CI4 frame with entry 3's bytes. */
    const uint8_t info[4] = {1, 0, 1, 1}, direct_info[4] = {2, 0, 1, 1};
    const uint8_t frame[2] = {0x12, 0x21}, direct[16] = {7};
    uint8_t red[32] = {0}, blue[32] = {0}, swapped[32] = {0};
    red[2] = 0xF8, red[3] = 0x01;
    blue[2] = 0x00, blue[3] = 0x3F;
    for (size_t c = 0; c < sizeof red; c += 2) { /* the red palette as the game holds it after colour mode 1 */
        const unsigned v = inst_world_recolour(1, (unsigned)red[c] << 8 | red[c + 1]);
        swapped[c] = (uint8_t)(v >> 8);
        swapped[c + 1] = (uint8_t)v;
    }
    const uint8_t ci8_info[4] = {0, 0, 1, 1}, ci8_frame[4] = {0, 1, 2, 20};
    uint8_t first[64] = {0}, second[64] = {0};
    second[40] = 0x55; /* colour 20 differs */
    snprintf(path, sizeof path, "%s/textures/world/0005", top);
    (void)make_dir(path);
    const uint8_t red_picture[16] = {248, 0, 0, 255, 248, 0, 0, 255, 248, 0, 0, 255, 0, 0, 0, 0};
    const uint8_t blue_picture[16] = {0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 0, 0};
    const uint8_t other_picture[16] = {1, 1, 1, 255, 1, 1, 1, 255, 1, 1, 1, 255, 1, 1, 1, 255};
    snprintf(path, sizeof path, "%s/textures/world/0003/f00p00.png", top);
    write_picture(path, red_picture);
    snprintf(path, sizeof path, "%s/textures/world/0003/f00p01.png", top);
    write_picture(path, blue_picture);
    snprintf(path, sizeof path, "%s/textures/world/0009/f00p00.png", top);
    write_picture(path, other_picture);
    snprintf(path, sizeof path, "%s/textures/world/0009/f01p00.png", top);
    write_picture(path, other_picture);
    snprintf(path, sizeof path, "%s/textures/world/0005/f00p00.png", top);
    write_picture(path, red_picture);
    snprintf(path, sizeof path, "%s/textures/world/0005/f00p01.png", top);
    write_picture(path, blue_picture);
    snprintf(path, sizeof path, "%s/textures/world/index.txt", top);
    FILE *f = fopen(path, "w");
    Test_Check(f != NULL, "write the index");
    fprintf(f, "f %016llx 3 0\n", (unsigned long long)inst_world_frame_key(info, frame, sizeof frame));
    fprintf(f, "p %016llx 3 0 0 32 %016llx\n", (unsigned long long)inst_world_palette_key(red, sizeof red),
            (unsigned long long)inst_world_key(INST_WORLD_KEY_SEED, red, sizeof red));
    fprintf(f, "p %016llx 3 0 1 32 %016llx\n", (unsigned long long)inst_world_palette_key(swapped, sizeof swapped),
            (unsigned long long)inst_world_key(INST_WORLD_KEY_SEED, swapped, sizeof swapped));
    fprintf(f, "p %016llx 3 1 0 32 %016llx\n", (unsigned long long)inst_world_palette_key(blue, sizeof blue),
            (unsigned long long)inst_world_key(INST_WORLD_KEY_SEED, blue, sizeof blue));
    /* two CI8 palettes of entry 5 that agree in their first 16 colours and differ after: the whole key picks one */
    fprintf(f, "f %016llx 5 0\n", (unsigned long long)inst_world_frame_key(ci8_info, ci8_frame, sizeof ci8_frame));
    fprintf(f, "p %016llx 5 0 0 64 %016llx\n", (unsigned long long)inst_world_palette_key(first, sizeof first),
            (unsigned long long)inst_world_key(INST_WORLD_KEY_SEED, first, sizeof first));
    fprintf(f, "p %016llx 5 1 0 64 %016llx\n", (unsigned long long)inst_world_palette_key(second, sizeof second),
            (unsigned long long)inst_world_key(INST_WORLD_KEY_SEED, second, sizeof second));
    fprintf(f, "f %016llx 9 0\n", (unsigned long long)inst_world_frame_key(direct_info, direct, sizeof direct));
    fprintf(f, "f %016llx 9 1\n", (unsigned long long)inst_world_frame_key(info, frame, sizeof frame));
    Test_Check(!fclose(f), "close the index");

    InstTexturePack *pack = inst_texture_pack_open(top);
    Test_Check(pack && inst_texture_pack_frames(pack) == 4 && inst_texture_pack_palettes(pack) == 5, "the index reads");
    InstWorldImage image;
    /* the game's copy of the second palette as a rebuilt block holds it: the last section, with bytes after it */
    uint8_t open_second[96];
    memcpy(open_second, second, sizeof second);
    memset(open_second + sizeof second, 0xAB, sizeof open_second - sizeof second);
    Test_Check(!inst_texture_pack_image(pack, ci8_info, ci8_frame, sizeof ci8_frame, open_second, sizeof open_second,
                                        &image) && !memcmp(image.rgba, blue_picture, 16),
               "palettes that agree in their first 16 colours are told apart by their whole bytes");
    free(image.rgba);
    Test_Check(!inst_texture_pack_image(pack, ci8_info, ci8_frame, sizeof ci8_frame, first, sizeof first, &image) &&
                   !memcmp(image.rgba, red_picture, 16),
               "and the other one is found as well");
    free(image.rgba);
    Test_Check(!inst_texture_pack_image(pack, info, frame, sizeof frame, red, sizeof red, &image) && image.width == 2 &&
                   image.height == 2 && !memcmp(image.rgba, red_picture, 16),
               "a frame in its first palette is its PNG as it is");
    free(image.rgba);
    Test_Check(!inst_texture_pack_image(pack, info, frame, sizeof frame, blue, sizeof blue, &image) &&
                   !memcmp(image.rgba, blue_picture, 16),
               "a frame in its second palette is that palette's PNG");
    free(image.rgba);
    Test_Check(!inst_texture_pack_image(pack, info, frame, sizeof frame, swapped, sizeof swapped, &image) &&
                   image.rgba[0] == 0 && image.rgba[1] == 255 && image.rgba[2] == 0 && image.rgba[3] == 255 && !image.rgba[15],
               "a palette in colour mode 1 gives the PNG with red and green swapped");
    free(image.rgba);
    Test_Check(!inst_texture_pack_image(pack, direct_info, direct, sizeof direct, NULL, 0, &image) &&
                   !memcmp(image.rgba, other_picture, 16),
               "a format with no palette is its frame's PNG");
    free(image.rgba);
    const uint8_t unknown[32] = {9};
    Test_Check(inst_texture_pack_image(pack, info, frame, sizeof frame, unknown, sizeof unknown, &image) == -1 && !image.rgba,
               "a palette the index does not hold finds nothing, not another entry's");
    Test_Check(inst_texture_pack_image(pack, info, frame, sizeof frame, NULL, 0, &image) == -1,
               "a paletted frame with no palette finds nothing");
    const uint8_t other_frame[2] = {0x33, 0x33};
    Test_Check(inst_texture_pack_image(pack, info, other_frame, sizeof other_frame, red, sizeof red, &image) == -1,
               "a frame the index does not hold finds nothing");
    inst_texture_pack_close(pack);
    Test_Check(!inst_texture_pack_open("texture_pack_work/none"), "a folder with no index opens no pack");
}

/* The texture resources of a whole ROM. The game requests a texture by cartridge address, so a texture could lie
 * outside the world's texture group: every RNC stream whose CRCs hold and that unpacks to a texture resource decoding in
 * every frame and palette is counted, by format, with how many lie inside the world slice. */
typedef struct {
    size_t found, formats[6], in_world;
} ScanCount;

static ScanCount scan_rom(const uint8_t *rom, size_t size) {
    ScanCount c = {0};
    for (size_t at = 0; at + 18 <= size; ++at) {
        if (rom[at] != 'R' || rom[at + 1] != 'N' || rom[at + 2] != 'C' || (rom[at + 3] != 1 && rom[at + 3] != 2))
            continue;
        uint8_t *owned = NULL;
        size_t unpacked = 0;
        const uint8_t *block = inst_rnc_unpack_block(rom + at, size - at, &owned, &unpacked);
        InstWorldTexture shape;
        bool whole = block && owned && !inst_world_texture_shape(block, unpacked, &shape) && shape.format < 6 &&
                     (!inst_world_paletted(shape.format) || shape.palettes);
        const size_t palettes = whole && inst_world_paletted(shape.format) ? shape.palettes : 1;
        for (size_t f = 0; whole && f < shape.frames; ++f)
            for (size_t p = 0; whole && p < palettes; ++p) {
                InstWorldImage image;
                whole = !inst_world_texture_rgba(block, unpacked, f, p, &image);
                free(image.rgba);
            }
        if (whole) {
            c.found++;
            c.formats[shape.format]++;
            c.in_world += at >= 0x50f768 && at < 0x7a0ae8;
        }
        free(owned);
    }
    return c;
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
    decode();
    keys();
    pack_reader();
    sprites();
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
    fflush(stdout);
    Test_Check(audit.textures == 507 && audit.textures_read + audit.textures_empty == 507, "all 507 world textures read");
    Test_Check(audit.sprites == 69 && audit.sprites_read == 69, "all 69 sprites decode");
    real_textures(rom + 0x50f768, 0x7a0ae8 - 0x50f768, audit.textures);
    {
        const ScanCount scan = scan_rom(rom, (size_t)size);
        printf("world: the ROM holds %zu texture resources, %zu in the world slice, by format %zu %zu %zu %zu %zu %zu\n",
               scan.found, scan.in_world, scan.formats[0], scan.formats[1], scan.formats[2], scan.formats[3],
               scan.formats[4], scan.formats[5]);
        fflush(stdout);
        Test_Check(scan.found == audit.textures && scan.in_world == audit.textures,
                   "every texture resource of the ROM is in the world's texture group, which the installer exports");
    }
    real_sprites(rom + 0x50f768, 0x7a0ae8 - 0x50f768, audit.sprites);
    free(rom);
    return 0;
}
