/* SPDX-License-Identifier: GPL-3.0-or-later */
/* inst_world.c: packs, texture resources, root groups and sprite bundles, all built here. */
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_world.h"
#include "pwtc.h"

enum { BLOCK_MAX = 12288, BUNDLE_MAX = 16384, WORLD_MAX = 65536 };

/* A texture resource: info, frames pack, palettes pack (left out when palette_size is 0). */
static size_t build_texture(uint8_t *out, unsigned format, unsigned log2_w, unsigned log2_h,
                            const uint8_t *texels, size_t texel_size, const uint8_t *palette,
                            size_t palette_size) {
    const uint8_t info[4] = {(uint8_t)format, 7, (uint8_t)log2_w, (uint8_t)log2_h};
    static uint8_t frames[BLOCK_MAX], palettes[1024];
    const Part frame = {texels, texel_size}, colours = {palette, palette_size};
    const size_t frames_size = build_pack(frames, &frame, 1);
    const size_t palettes_size = build_pack(palettes, &colours, 1);
    const Part parts[3] = {{info, sizeof info}, {frames, frames_size}, {palettes, palettes_size}};
    return build_pack(out, parts, palette_size ? 3 : 2);
}

static void packs(Digest *d) {
    uint8_t pack[64];
    const Part parts[3] = {{(const uint8_t *)"abc", 3}, {NULL, 0}, {(const uint8_t *)"de", 2}};
    const size_t size = build_pack(pack, parts, 3);
    const uint8_t *out;
    size_t length;
    CHECK(inst_world_pack_count(pack, size) == 3);
    CHECK(!inst_world_pack_section(pack, size, 0, &out, &length) && length == 3 &&
          !memcmp(out, "abc", 3));
    CHECK(!inst_world_pack_section(pack, size, 1, &out, &length) && length == 0);
    CHECK(!inst_world_pack_section(pack, size, 2, &out, &length) && length == 2 &&
          !memcmp(out, "de", 2));
    CHECK(inst_world_pack_section(pack, size, 3, &out, &length) == -1);
    CHECK(inst_world_pack_section(pack, size, SIZE_MAX, &out, &length) == -1);
    CHECK(inst_world_pack_count(pack, 7) == 0);
    static const uint32_t counts[] = {0, 6, 0x40000000u, 0xFFFFFFFFu};
    for (size_t i = 0; i < sizeof counts / sizeof *counts; ++i) {
        put_be32(pack, counts[i]);
        CHECK(inst_world_pack_count(pack, size) == 0);
        CHECK(inst_world_pack_section(pack, size, 0, &out, &length) == -1);
    }
    put_be32(pack, 3);
    put_be32(pack + 4, 19); /* into the offset table */
    CHECK(inst_world_pack_section(pack, size, 0, &out, &length) == -1);
    put_be32(pack + 4, 23);
    put_be32(pack + 8, 22); /* start after end, overlapping the next */
    CHECK(inst_world_pack_section(pack, size, 0, &out, &length) == -1);
    put_be32(pack + 8, (uint32_t)size + 1);
    CHECK(inst_world_pack_section(pack, size, 0, &out, &length) == -1);
    digest_bytes(d, pack, size);
}

/* Shape and pixels of one frame and palette. The image is the caller's to free. */
static int rgba_of(Digest *d, const uint8_t *block, size_t size, InstWorldImage *image) {
    uint8_t *copy = exact_copy(block, size);
    InstWorldTexture shape;
    const int shaped = inst_world_texture_shape(copy, size, &shape);
    memset(image, pwtc_fill, sizeof *image);
    const int rc = inst_world_texture_rgba(copy, size, 0, 0, image);
    uint64_t key = 0;
    const int keyed = inst_world_texture_frame_key(copy, size, 0, &key);
    free(copy);
    digest_value(d, shaped);
    digest_value(d, shape.format);
    digest_value(d, shape.width);
    digest_value(d, shape.height);
    digest_value(d, (long long)shape.frames);
    digest_value(d, (long long)shape.palettes);
    digest_value(d, (long long)shape.frame_bytes);
    digest_value(d, keyed);
    digest_value(d, keyed ? 0 : (long long)key);
    digest_value(d, rc);
    if (rc)
        CHECK(!image->rgba && !image->width && !image->height);
    else
        digest_bytes(d, image->rgba, (size_t)image->width * image->height * 4);
    return rc;
}

static void expect_pixels(Digest *d, const uint8_t *block, size_t size, unsigned w, unsigned h,
                          const uint8_t *expected) {
    InstWorldImage image;
    CHECK(!rgba_of(d, block, size, &image));
    CHECK(image.width == w && image.height == h);
    CHECK(!memcmp(image.rgba, expected, (size_t)w * h * 4));
    free(image.rgba);
}

static void refused(Digest *d, const uint8_t *block, size_t size) {
    InstWorldImage image;
    CHECK(rgba_of(d, block, size, &image) == -1);
}

static void paletted_formats(Digest *d) {
    static const uint8_t palette[4] = {0xF8, 0x01, 0x07, 0xC0}; /* opaque red, clear green */
    static const uint8_t expected[16] = {255, 0, 0, 255, 0, 255, 0, 0, 0, 0, 0, 0, 255, 0, 0, 255};
    static const uint8_t ci8[4] = {0, 1, 2, 0}; /* index 2 is past the palette */
    static const uint8_t ci4[2] = {0x01, 0x20}; /* high nibble first */
    static const uint8_t ci4_narrow[3] = {0x0F, 0x1F,
                                          0x2F}; /* one pixel rows: the low nibble is unused */
    static uint8_t block[BLOCK_MAX];
    size_t size = build_texture(block, 0, 2, 0, ci8, 4, palette, 4);
    expect_pixels(d, block, size, 4, 1, expected);
    size = build_texture(block, 1, 2, 0, ci4, 2, palette, 4);
    expect_pixels(d, block, size, 4, 1, expected);
    size = build_texture(block, 1, 0, 2, ci4_narrow, 3, palette, 4);
    InstWorldImage image;
    CHECK(rgba_of(d, block, size, &image) == -1); /* 4 rows need 4 bytes */
    size = build_texture(block, 1, 0, 1, ci4_narrow, 2, palette, 4);
    static const uint8_t two[8] = {255, 0, 0, 255, 0, 255, 0, 0};
    expect_pixels(d, block, size, 1, 2, two);
    static const uint8_t ia[4] = {0x40, 0x80, 0xC0, 0xFF};
    static const uint8_t ia_expected[8] = {0x40, 0x40, 0x40, 0x80, 0xC0, 0xC0, 0xC0, 0xFF};
    static const uint8_t ia_texels[1] = {0x01};
    size = build_texture(block, 3, 1, 0, ia_texels, 1, ia, 4);
    expect_pixels(d, block, size, 2, 1, ia_expected);
    /* no palette section, a palette shorter than one colour, a palette that does not exist */
    size = build_texture(block, 0, 2, 0, ci8, 4, NULL, 0);
    refused(d, block, size);
    size = build_texture(block, 0, 2, 0, ci8, 4, palette, 1);
    refused(d, block, size);
    size = build_texture(block, 0, 2, 0, ci8, 4, palette, 4);
    CHECK(inst_world_texture_rgba(block, size, 0, 1, &image) == -1);
    CHECK(inst_world_texture_rgba(block, size, 1, 0, &image) == -1);
    const uint8_t *bytes;
    size_t length;
    CHECK(!inst_world_texture_frame(block, size, 0, &bytes, &length) && length == 4 &&
          !memcmp(bytes, ci8, 4));
    CHECK(!inst_world_texture_palette(block, size, 0, &bytes, &length) && length == 4 &&
          !memcmp(bytes, palette, 4));
    CHECK(inst_world_texture_frame(block, size, 1, &bytes, &length) == -1);
    CHECK(inst_world_texture_palette(block, size, 1, &bytes, &length) == -1);
}

static void direct_formats(Digest *d) {
    static uint8_t block[BLOCK_MAX], texels[BLOCK_MAX], expected[64 * 64 * 4];
    for (size_t i = 0; i < (size_t)8 * 4; ++i)
        texels[i] = (uint8_t)(i * 9);
    size_t size = build_texture(block, 2, 2, 1, texels, 32, NULL, 0);
    expect_pixels(d, block, size, 4, 2, texels);
    /* RGBA16 32 by 32 and I4 64 by 64: the info's sizes are ignored, odd rows swap the halves of
     * each 64 bit word */
    for (size_t y = 0; y < 32; ++y)
        for (size_t x = 0; x < 32; ++x) {
            const unsigned on = (unsigned)(x + y) & 1u, five = (unsigned)x;
            put_be16(texels + ((y * 64 + 2 * x) ^ (y & 1u ? 4u : 0u)),
                     five << 11u | (unsigned)y << 1u | on);
            uint8_t *o = expected + 4 * (y * 32 + x);
            o[0] = (uint8_t)(five << 3u | five >> 2u);
            o[1] = 0;
            o[2] = (uint8_t)(y << 3u | y >> 2u);
            o[3] = on ? 255 : 0;
        }
    size = build_texture(block, 4, 1, 1, texels, 2048, NULL, 0);
    expect_pixels(d, block, size, 32, 32, expected);
    size = build_texture(block, 4, 1, 1, texels, 2047, NULL, 0);
    refused(d, block, size);
    memset(texels, 0, 2048);
    for (size_t y = 0; y < 64; ++y)
        for (size_t x = 0; x < 64; ++x) {
            const unsigned n = (unsigned)(x + 3 * y) & 15u;
            texels[(y * 32 + x / 2) ^ (y & 1u ? 4u : 0u)] |= (uint8_t)(x & 1u ? n : n << 4u);
            memset(expected + 4 * (y * 64 + x), (int)(n * 17), 4);
        }
    size = build_texture(block, 5, 0, 0, texels, 2048, NULL, 0);
    expect_pixels(d, block, size, 64, 64, expected);
    size = build_texture(block, 5, 0, 0, texels, 2047, NULL, 0);
    refused(d, block, size);
}

static void texture_refusals(Digest *d) {
    static uint8_t block[BLOCK_MAX], texels[64];
    static const uint8_t palette[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    static const unsigned formats[] = {6, 7, 128, 255};
    for (size_t i = 0; i < sizeof formats / sizeof *formats; ++i) {
        const size_t size = build_texture(block, formats[i], 1, 1, texels, 64, palette, 8);
        InstWorldTexture shape;
        CHECK(inst_world_texture_shape(block, size, &shape) == -1);
        refused(d, block, size);
    }
    for (unsigned format = 0; format < 4; ++format) {
        const size_t size =
            build_texture(block, format, 9, 200, texels, 64, palette, 8); /* sizes clamp to 512 */
        refused(d, block, size);
    }
    const size_t size = build_texture(block, 0, 2, 2, texels, 16, palette, 8);
    InstWorldImage image;
    for (size_t n = 0; n < size; ++n)
        if (!rgba_of(d, block, n, &image))
            free(image.rgba);
    for (size_t i = 0; i < size; ++i) {
        static const uint8_t flips[] = {0x01, 0x80, 0xFF};
        for (size_t f = 0; f < sizeof flips; ++f) {
            block[i] ^= flips[f];
            if (!rgba_of(d, block, size, &image))
                free(image.rgba);
            block[i] ^= flips[f];
        }
    }
}

static void keys_and_colours(Digest *d) {
    static const uint8_t info[4] = {0, 7, 1, 1}, bytes[40] = {1, 2, 3, 4, 5};
    CHECK(inst_world_frame_bytes(info) == 4);
    CHECK(inst_world_frame_key(info, bytes, 4) == inst_world_frame_key(info, bytes, 40));
    CHECK(inst_world_frame_key(info, bytes, 3) != inst_world_frame_key(info, bytes, 4));
    CHECK(inst_world_palette_key(bytes, 32) == inst_world_palette_key(bytes, 40));
    CHECK(inst_world_frame_bytes((const uint8_t[4]){6, 0, 1, 1}) == 0);
    for (unsigned mode = 0; mode <= INST_WORLD_COLOUR_MODES; ++mode)
        for (unsigned v = 0; v <= 0xFFFFu; v += 257) {
            CHECK(inst_world_recolour(mode, v) <= 0xFFFFu);
            CHECK((inst_world_recolour(mode, v) & 1u) == (v & 1u) || mode == 4);
        }
    CHECK(inst_world_recolour(1, 0xF801u) == 0x07C1u);
    digest_value(d, (long long)inst_world_frame_key(info, bytes, 40));
}

/* A bundle of one frame for each tag given, tiled as the game's tool does. Padding and low colour
 * bits are random when rough, else zero and one. */
static size_t build_bundle(uint8_t *out, const uint8_t *tags, const unsigned (*sizes)[2],
                           size_t frames, int rough) {
    uint32_t seed = 41;
    size_t pos = 8 + 8 * frames;
    memset(out, 0, pos);
    put_be16(out, (unsigned)frames);
    put_be16(out + 2, 0x1234);
    for (size_t f = 0; f < frames; ++f) {
        const unsigned width = sizes[f][0], height = sizes[f][1], cols = (width + 31) / 32,
                       rows = (height + 31) / 32;
        put_be32(out + 8 + 8 * f, (uint32_t)pos);
        out[8 + 8 * f + 4] = tags[f];
        put_be16(out + pos, cols);
        put_be16(out + pos + 2, rows);
        put_be16(out + pos + 4, width);
        put_be16(out + pos + 6, height);
        pos += 8;
        for (unsigned r = 0; r < rows; ++r)
            for (unsigned c = 0; c < cols; ++c) {
                const unsigned rest_w = width - 32 * c, rest_h = height - 32 * r;
                const unsigned wd = rest_w < 32 ? (rest_w + 15) / 16 * 16 : 32,
                               ht = rest_h < 32 ? rest_h : 32;
                const size_t area = (size_t)wd * ht, colour = tags[f] ? 0 : 2 * area;
                put_be32(out + pos, wd);
                put_be32(out + pos + 4, ht);
                pos += 8;
                memset(out + pos, 0, colour + area / 2);
                for (size_t k = 0; k < area; ++k) {
                    const int inside = (size_t)32 * c + k % wd < width;
                    if (!inside && !rough)
                        continue;
                    if (!tags[f])
                        put_be16(out + pos + 2 * k, (noise(&seed) & 0xFFFFu) | (rough ? 0u : 1u));
                    out[pos + colour + k / 2] |=
                        (uint8_t)((noise(&seed) & 15u) << (k & 1u ? 0u : 4u));
                }
                pos += colour + area / 2;
            }
    }
    return pos;
}

static const uint8_t bundle_tags[2] = {0, 1};
static const unsigned bundle_sizes[2][2] = {{35, 33}, {17, 2}};

static int export_of(Digest *d, const uint8_t *bundle, size_t size, InstWorldSpriteFiles *files) {
    uint8_t *copy = exact_copy(bundle, size);
    memset(files, pwtc_fill, sizeof *files);
    const int rc = inst_world_sprite_export(copy, size, files);
    free(copy);
    digest_value(d, rc);
    if (rc)
        CHECK(!files->file && !files->tags && !files->frames);
    else
        for (size_t f = 0; f < files->frames; ++f)
            digest_bytes(d, files->file[f].data, files->file[f].size);
    int w = 0, h = 0;
    copy = exact_copy(bundle, size);
    uint8_t *pixels = inst_sprite_decode_bundle(copy, size, 0, &w, &h);
    free(copy);
    digest_value(d, pixels != NULL);
    if (pixels)
        digest_bytes(d, pixels, (size_t)w * (size_t)h * 4);
    free(pixels);
    return rc;
}

static void sprite_round_trip(Digest *d, int rough) {
    static uint8_t bundle[BUNDLE_MAX];
    const size_t size = build_bundle(bundle, bundle_tags, bundle_sizes, 2, rough);
    InstWorldSpriteFiles files;
    CHECK(!export_of(d, bundle, size, &files));
    CHECK(files.id == 0x1234 && files.frames == 2 && files.tags[0] == 0 && files.tags[1] == 1);
    uint8_t *back = NULL;
    size_t back_size = 0;
    const size_t before = pwtc_png_extras;
    CHECK(!inst_world_sprite_import(&files, &back, &back_size));
    CHECK(back_size == size && !memcmp(back, bundle, size));
    CHECK(rough ? pwtc_png_extras == before + 2 : pwtc_png_extras == before);
    free(back);
    inst_world_sprite_files_free(&files);
    inst_world_sprite_files_free(&files); /* an emptied set may be released again */
}

static void sprite_refusals(Digest *d) {
    static uint8_t bundle[BUNDLE_MAX], bad[BUNDLE_MAX + 1];
    const size_t size = build_bundle(bundle, bundle_tags, bundle_sizes, 2, 0);
    InstWorldSpriteFiles files;
    /* frame count 0 and huge, reserved word, tag, table padding, offset, column count, tile header
     */
    static const struct {
        size_t at;
        uint8_t value;
    } damage[] = {{1, 0}, {0, 0xFF}, {7, 1}, {12, 2}, {13, 1}, {11, 25}, {25, 3}, {35, 48}};
    for (size_t i = 0; i < sizeof damage / sizeof *damage; ++i) {
        memcpy(bad, bundle, size);
        bad[damage[i].at] = damage[i].value;
        CHECK(export_of(d, bad, size, &files) == -1);
    }
    memcpy(bad, bundle, size);
    bad[size] = 0;
    CHECK(export_of(d, bad, size + 1, &files) == -1);
    for (size_t n = 0; n < size; n += n < 64 ? 1 : 97)
        CHECK(export_of(d, bundle, n, &files) == -1);
    for (size_t i = 0; i < 48; ++i) {
        memcpy(bad, bundle, size);
        bad[i] ^= 0xFFu;
        if (!export_of(d, bad, size, &files))
            inst_world_sprite_files_free(&files);
    }

    uint8_t *out = bundle, tags[1] = {0};
    size_t out_size = 1;
    InstWorldFile file = {(uint8_t *)"not a png", 9};
    InstWorldSpriteFiles in = {.id = 1, .frames = 0, .tags = tags, .file = &file};
    CHECK(inst_world_sprite_import(&in, &out, &out_size) == -1 && !out && !out_size);
    in.frames = 4097;
    CHECK(inst_world_sprite_import(&in, &out, &out_size) == -1);
    in.frames = 1;
    CHECK(inst_world_sprite_import(&in, &out, &out_size) == -1);
    tags[0] = 2;
    CHECK(inst_world_sprite_import(&in, &out, &out_size) == -1);
    tags[0] = 0;
    uint8_t gray_row[1] = {0};
    const InstPng gray = {
        .width = 1, .height = 1, .depth = 8, .type = INST_PNG_GRAY, .stride = 1, .rows = gray_row};
    CHECK(!inst_png_write(&gray, &file.data, &file.size));
    CHECK(inst_world_sprite_import(&in, &out, &out_size) == -1);
    free(file.data);
    /* private chunks that do not fit the picture: cut short, a count past the chunk, a place past
     * the picture */
    uint8_t rgba_row[4] = {0};
    uint8_t chunk[8] = {0, 0, 0, 1, 0, 0, 0, 1};
    static const size_t chunk_sizes[] = {3, 7, 8};
    for (size_t i = 0; i < 3; ++i) {
        const InstPng image = {.width = 1,
                               .height = 1,
                               .depth = 8,
                               .type = INST_PNG_RGBA,
                               .stride = 4,
                               .rows = rgba_row,
                               .extra = chunk,
                               .extra_size = chunk_sizes[i]};
        CHECK(!inst_png_write(&image, &file.data, &file.size));
        CHECK(inst_world_sprite_import(&in, &out, &out_size) == -1);
        free(file.data);
    }
}

static void world_slice(Digest *d) {
    static uint8_t texture[BLOCK_MAX], packed[2 * BLOCK_MAX], textures[WORLD_MAX],
        sprites[WORLD_MAX], world[WORLD_MAX], bundle[BUNDLE_MAX];
    static const uint8_t texels[4] = {0, 1, 1, 0}, palette[8] = {0xF8, 1, 7, 0xC1, 0, 0, 0, 0};
    const size_t texture_size = build_texture(texture, 0, 1, 1, texels, 4, palette, 8);
    const size_t packed_size = build_rnc2(packed, texture, texture_size);
    const size_t bundle_size = build_bundle(bundle, bundle_tags, bundle_sizes, 2, 1);
    const Part texture_parts[4] = {
        {texture, texture_size}, {NULL, 0}, {(const uint8_t *)"junk", 4}, {packed, packed_size}};
    const Part sprite_parts[2] = {{bundle, bundle_size}, {NULL, 0}};
    Part roots[INST_WORLD_GROUP_SPRITES + 1] = {0};
    roots[INST_WORLD_GROUP_TEXTURES] = (Part){textures, build_pack(textures, texture_parts, 4)};
    roots[INST_WORLD_GROUP_SPRITES] = (Part){sprites, build_pack(sprites, sprite_parts, 2)};
    const size_t size = build_pack(world, roots, INST_WORLD_GROUP_SPRITES + 1);

    InstWorldAudit audit;
    memset(&audit, pwtc_fill, sizeof audit);
    CHECK(!inst_world_audit(world, size, &audit));
    CHECK(audit.textures == 4 && audit.textures_empty == 1 && audit.textures_read == 2);
    CHECK(audit.formats[0] == 2 && audit.frames == 2 && audit.palettes == 2);
    CHECK(audit.sprites == 2 && audit.sprites_read == 1 && audit.sprite_frames == 2);
    digest_bytes(d, &audit, sizeof audit);

    size_t count = 0;
    CHECK(!inst_world_group_count(world, size, INST_WORLD_GROUP_TEXTURES, &count) && count == 4);
    CHECK(inst_world_group_count(world, size, 0, &count) == -1);
    CHECK(inst_world_group_count(world, size, 17, &count) == -1);
    uint8_t *owned;
    const uint8_t *bytes;
    size_t length;
    CHECK(!inst_world_group_entry(world, size, INST_WORLD_GROUP_TEXTURES, 0, &owned, &bytes,
                                  &length));
    CHECK(!owned && length == texture_size && !memcmp(bytes, texture, length));
    CHECK(!inst_world_group_entry(world, size, INST_WORLD_GROUP_TEXTURES, 3, &owned, &bytes,
                                  &length));
    CHECK(owned && length == texture_size && !memcmp(bytes, texture, length));
    free(owned);
    for (size_t i = 1; i <= 4; i += 3)
        CHECK(inst_world_group_entry(world, size, INST_WORLD_GROUP_TEXTURES, i, &owned, &bytes,
                                     &length) == -1 &&
              !owned);
    CHECK(!inst_world_texture_block(world, size, 3, &owned, &bytes, &length));
    CHECK(owned && length == texture_size && !memcmp(bytes, texture, length));
    free(owned);
    CHECK(inst_world_texture_block(world, size, 1, &owned, &bytes, &length) == -1);
    CHECK(!inst_world_sprite_block(world, size, 0, &owned, &bytes, &length));
    CHECK(!owned && length == bundle_size && !memcmp(bytes, bundle, length));
    CHECK(inst_world_sprite_block(world, size, 1, &owned, &bytes, &length) == -1);
    CHECK(inst_world_sprite_block(world, size, 2, &owned, &bytes, &length) == -1);

    /* a damaged stream: each checksum and each size */
    static const size_t damage[] = {4, 8, 12, 14, 19};
    uint8_t *at = textures + (size_t)textures[4 + 4 * 3 + 2] * 256 + textures[4 + 4 * 3 + 3];
    const size_t group = (size_t)world[4 + 4 * INST_WORLD_GROUP_TEXTURES + 2] * 256 +
                         world[4 + 4 * INST_WORLD_GROUP_TEXTURES + 3];
    for (size_t i = 0; i < sizeof damage / sizeof *damage; ++i) {
        uint8_t *byte = world + group + (at - textures) + damage[i];
        *byte ^= 0x80u;
        CHECK(inst_world_texture_block(world, size, 3, &owned, &bytes, &length) == -1 && !owned);
        *byte ^= 0x80u;
    }
    static const size_t cuts[] = {0, 7, 8, 75, 76, 100};
    for (size_t i = 0; i < sizeof cuts / sizeof *cuts; ++i) {
        uint8_t *copy = exact_copy(world, cuts[i]);
        CHECK(inst_world_audit(copy, cuts[i], &audit) == -1);
        CHECK(inst_world_texture_block(copy, cuts[i], 0, &owned, &bytes, &length) == -1);
        CHECK(inst_world_sprite_block(copy, cuts[i], 0, &owned, &bytes, &length) == -1);
        free(copy);
    }
}

static void scenario(Digest *d) {
    packs(d);
    paletted_formats(d);
    direct_formats(d);
    texture_refusals(d);
    keys_and_colours(d);
    sprite_round_trip(d, 0);
    sprite_round_trip(d, 1);
    sprite_refusals(d);
    world_slice(d);
}

int main(void) {
    run_poisoned(scenario);
    return 0;
}
