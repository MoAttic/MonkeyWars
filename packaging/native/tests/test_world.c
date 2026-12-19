/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_world.h"
#include "packaging/native/inst_png.h"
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

/* A pack of the given sections. Returns its length. */
static size_t make_pack(uint8_t *out, const uint8_t *const *sections, const size_t *sizes, size_t count) {
    return inst_world_pack_write(sections, sizes, count, out);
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

static uint8_t scratch[1 << 18], again[1 << 18];

/* Exports a synthetic texture, imports the files and compares the bytes. */
static void round_trip(unsigned format, unsigned log_w, unsigned log_h, size_t frame_bytes, size_t frames, size_t palettes,
                       const char *what) {
    size_t n = make_texture(scratch, format, log_w, log_h, frame_bytes, frames, palettes);
    InstWorldTextureFiles files;
    Test_Check(inst_world_texture_export(scratch, n, &files) == 0 && files.frames == frames && files.palettes == palettes, what);
    uint8_t *block;
    size_t size;
    Test_Check(inst_world_texture_import(&files, &block, &size) == 0 && size == n && !memcmp(block, scratch, n), what);
    free(block);
    inst_world_texture_files_free(&files);
    Test_Check(!files.file && !files.frames, "the files are released");
}

static void export_import(void) {
    round_trip(0, 3, 3, 64, 1, 1, "a CI8 texture goes through its files and back");
    round_trip(1, 4, 3, 64, 2, 2, "a CI4 texture of two frames and two palettes");
    round_trip(3, 2, 2, 8, 3, 1, "a CI4 texture with IA16 colours");
    round_trip(0, 9, 0, 512, 1, 4, "the widest texture, 512 by 1");

    /* an edit to a frame changes the block at that pixel alone */
    size_t n = make_texture(scratch, 0, 3, 3, 64, 2, 1);
    InstWorldTextureFiles files;
    Test_Check(inst_world_texture_export(scratch, n, &files) == 0, "export for the edit");
    InstPng image;
    Test_Check(inst_png_read(files.file[1].data, files.file[1].size, &image) == 0, "the second frame is a PNG");
    Test_Check(image.type == INST_PNG_INDEXED && image.depth == 8 && image.width == 8 && image.height == 8 &&
                   image.palette_count == 256 && image.alpha_count == 256,
               "an indexed 8 bit PNG of the texture's size showing the first palette");
    image.rows[10] = 0x5a;
    free(files.file[1].data);
    Test_Check(inst_png_write(&image, &files.file[1].data, &files.file[1].size) == 0, "write the edited frame");
    inst_png_free(&image);
    uint8_t *block;
    size_t size;
    Test_Check(inst_world_texture_import(&files, &block, &size) == 0 && size == n, "import the edited frame");
    size_t differing = 0, where = 0;
    for (size_t i = 0; i < n; ++i)
        if (block[i] != scratch[i]) {
            differing++;
            where = i;
        }
    Test_Check(differing == 1 && block[where] == 0x5a, "one byte differs and it is the pixel that was edited");
    free(block);

    /* an edit to a palette strip changes that palette's colour: red 31, green 0, blue 0, alpha set is 0xf801 */
    Test_Check(inst_png_read(files.file[2].data, files.file[2].size, &image) == 0 && image.width == 256 && image.height == 1 &&
                   image.type == INST_PNG_RGBA,
               "a palette is a strip of one pixel a colour");
    image.rows[4 * 7] = 255;
    image.rows[4 * 7 + 1] = 0;
    image.rows[4 * 7 + 2] = 0;
    image.rows[4 * 7 + 3] = 255;
    free(files.file[2].data);
    Test_Check(inst_png_write(&image, &files.file[2].data, &files.file[2].size) == 0, "write the edited strip");
    inst_png_free(&image);
    Test_Check(inst_world_texture_import(&files, &block, &size) == 0 && size == n, "import the edited palette");
    InstWorldTexture shape;
    Test_Check(inst_world_texture_shape(block, size, &shape) == 0 && shape.palettes == 1, "the texture still has its palette");
    int found = 0;
    for (size_t i = 0; i + 1 < size; ++i)
        found |= block[i] == 0xf8 && block[i + 1] == 0x01;
    Test_Check(found, "colour 7 of the palette is the red that was drawn");
    free(block);
    inst_world_texture_files_free(&files);

    /* what cannot be held exactly is refused */
    InstWorldTextureFiles none;
    n = make_texture(scratch, 2, 2, 2, 64, 1, 0);
    Test_Check(inst_world_texture_export(scratch, n, &none) == -1 && !none.file, "an RGBA32 texture is not exported");
    n = make_texture(scratch, 0, 3, 3, 63, 1, 1);
    Test_Check(inst_world_texture_export(scratch, n, &none) == -1, "a frame that is not its pixels' length is not exported");
    n = make_texture(scratch, 0, 3, 3, 64, 1, 0);
    Test_Check(inst_world_texture_export(scratch, n, &none) == -1, "a texture with no palette is not exported");
    n = make_texture(scratch, 0, 3, 3, 64, 1, 1);
    memcpy(again, scratch, n); /* the block with one byte more than the pack holds */
    again[n] = 0;
    Test_Check(inst_world_texture_export(again, n + 1, &none) == -1, "a block with bytes after the pack is not exported");
    Test_Check(inst_world_texture_export(scratch, 4, &none) == -1, "a block too small is not exported");

    /* imports that do not fit the info are refused */
    n = make_texture(scratch, 0, 3, 3, 64, 1, 1);
    Test_Check(inst_world_texture_export(scratch, n, &files) == 0, "export for the refusals");
    InstWorldTextureFiles mixed = files;
    mixed.info[0] = 2;
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == -1 && !block, "a format that is not held is refused");
    mixed = files;
    mixed.info[2] = 4; /* 16 wide: the frame PNG is 8 wide */
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == -1, "a frame of another width is refused");
    mixed = files;
    mixed.info[0] = 1; /* 4 bit: the frame PNG is 8 bit */
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == -1, "a frame of another depth is refused");
    mixed = files;
    mixed.frames = 0;
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == -1, "no frames is refused");
    mixed = files;
    mixed.palettes = 0;
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == -1, "no palettes is refused");
    mixed = files;
    mixed.file = NULL;
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == -1, "no files is refused");
    InstWorldFile swapped[2] = {files.file[1], files.file[0]};
    mixed = files;
    mixed.file = swapped;
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == -1, "a palette strip where a frame belongs is refused");
    InstWorldFile broken[2] = {{(uint8_t *)"not a png", 9}, files.file[1]};
    mixed.file = broken;
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == -1, "a frame that is no PNG is refused");
    InstWorldFile broken_strip[2] = {files.file[0], {(uint8_t *)"not a png", 9}};
    mixed.file = broken_strip;
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == -1, "a palette that is no PNG is refused");
    /* a palette strip two pixels high */
    InstPng tall = {.width = 4, .height = 2, .depth = 8, .type = INST_PNG_RGBA, .stride = 16};
    uint8_t tall_rows[32] = {0};
    tall.rows = tall_rows;
    InstWorldFile tall_file;
    Test_Check(inst_png_write(&tall, &tall_file.data, &tall_file.size) == 0, "a tall strip");
    InstWorldFile tall_set[2] = {files.file[0], tall_file};
    mixed.file = tall_set;
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == -1, "a palette strip that is not one pixel high is refused");
    free(tall_file.data);
    /* an RGB strip is read as opaque */
    InstPng rgb = {.width = 2, .height = 1, .depth = 8, .type = INST_PNG_RGB, .stride = 6};
    uint8_t rgb_rows[6] = {255, 0, 0, 0, 255, 0};
    rgb.rows = rgb_rows;
    InstWorldFile rgb_file;
    Test_Check(inst_png_write(&rgb, &rgb_file.data, &rgb_file.size) == 0, "an RGB strip");
    InstWorldFile rgb_set[2] = {files.file[0], rgb_file};
    mixed.file = rgb_set;
    Test_Check(inst_world_texture_import(&mixed, &block, &size) == 0, "an RGB palette strip is read");
    free(block);
    free(rgb_file.data);
    inst_world_texture_files_free(&files);
}

/* A frame PNG of width by height RGBA with the given extra bytes, from a pattern of colours the cartridge can hold. */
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

/* Every texture of a real ROM through its files and back: the unpacked bytes must come back exactly. */
static void real_textures(const uint8_t *world, size_t size, size_t count) {
    size_t exact = 0, skipped = 0, formats[4] = {0};
    for (size_t i = 0; i < count; ++i) {
        uint8_t *owned;
        const uint8_t *block;
        size_t block_size;
        Test_Check(inst_world_texture_block(world, size, i, &owned, &block, &block_size) == 0, "a texture block");
        InstWorldTextureFiles files;
        if (inst_world_texture_export(block, block_size, &files)) {
            skipped++;
            free(owned);
            continue;
        }
        uint8_t *back;
        size_t back_size;
        if (inst_world_texture_import(&files, &back, &back_size) == 0 && back_size == block_size &&
            !memcmp(back, block, block_size)) {
            exact++;
            formats[files.info[0]]++;
        } else {
            printf("world: texture %zu does not come back\n", i);
        }
        free(back);
        inst_world_texture_files_free(&files);
        free(owned);
    }
    printf("world: %zu textures through their PNG files and back exactly, %zu not exported, CI8 %zu CI4 %zu IA16 %zu\n", exact,
           skipped, formats[0], formats[1], formats[3]);
    fflush(stdout);
    Test_Check(exact == count && !skipped, "all 507 textures come back byte for byte");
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
    export_import();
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
    printf(", %zu rebuilt exactly and %zu not", audit.rebuilt_exact, audit.rebuilt_other);
    printf(", %zu sprites (%zu read), %zu sprite frames\n", audit.sprites, audit.sprites_read, audit.sprite_frames);
    fflush(stdout);
    Test_Check(audit.textures == 507 && audit.textures_read + audit.textures_empty == 507, "all 507 world textures read");
    Test_Check(audit.sprites == 69 && audit.sprites_read == 69, "all 69 sprites decode");
    Test_Check(audit.rebuilt_exact == 507 && !audit.rebuilt_other, "the 8 byte aligned pack writer reproduces every texture");
    real_textures(rom + 0x50f768, 0x7a0ae8 - 0x50f768, audit.textures);
    real_sprites(rom + 0x50f768, 0x7a0ae8 - 0x50f768, audit.sprites);
    free(rom);
    return 0;
}
