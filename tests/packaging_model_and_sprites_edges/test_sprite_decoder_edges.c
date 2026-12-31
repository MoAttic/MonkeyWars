/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile and odd sized input for the RNC unpacker, the sprite bundle and ROM sprite decoders, the
 * world sprite export and import and the texture codec. Run with the argument "private" it takes
 * the cases that carry the PNG private chunk: inst_png_free does not release that chunk, so those
 * run without leak detection. */
#include "fixtures.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_texture.h"
#include "packaging/native/inst_world.h"

#include <limits.h>
#include <stdio.h>

/* ---- RNC ---- */

static const uint8_t *unpack(const uint8_t *raw, size_t size, uint8_t **owned, size_t *out_size) {
    *owned = NULL;
    *out_size = 0;
    return inst_rnc_unpack_block(raw, size, owned, out_size);
}

static void rnc_headers(void) {
    uint8_t *owned;
    size_t size;
    static const uint8_t text[] = "monkey\0monkey\0\0";
    Bytes good = rnc2_of(text, sizeof text);
    const uint8_t *out = unpack(good.data, good.size, &owned, &size);
    Test_Check(out == owned && owned && size == sizeof text && !memcmp(out, text, size),
               "literals with embedded NULs");
    free(owned);
    Test_Check(good.size > 18, "a header and a payload");
    /* Under a header's length, or with another magic, the bytes are not a stream. */
    for (size_t n = 0; n < good.size; ++n) {
        uint8_t *copy = exact_copy(good.data, n);
        out = unpack(copy, n, &owned, &size);
        Test_Check(n < 18 ? out == copy && size == n && !owned : !out && !owned,
                   "a cut stream is raw or refused");
        free(copy);
    }
    good.data[3] = 3;
    out = unpack(good.data, good.size, &owned, &size);
    Test_Check(out == good.data && size == good.size, "version 3 is plain bytes");
    good.data[3] = 2;

    const uint32_t sizes[] = {0, 16u * 1024u * 1024u + 1u, 0x7FFFFFFFu, UINT32_MAX};
    for (size_t i = 0; i < 4; ++i) {
        uint8_t *copy = exact_copy(good.data, good.size);
        put32(copy + 4, sizes[i]);
        Test_Check(!unpack(copy, good.size, &owned, &size), "an unpacked size out of range");
        put32(copy + 4, sizeof text);
        put32(copy + 8, sizes[i]);
        Test_Check(!unpack(copy, good.size, &owned, &size), "a packed size out of range");
        free(copy);
    }
    for (size_t at = 12; at < good.size; ++at) {
        uint8_t *copy = exact_copy(good.data, good.size);
        copy[at] ^= 0xFFu;
        out = unpack(copy, good.size, &owned, &size);
        Test_Check((at == 16 || at == 17) ? out != NULL : !out, "a CRC or byte that is wrong");
        free(owned);
        free(copy);
    }
    free(good.data);
    Test_Check(inst_rnc_crc16(NULL, 0) == 0, "the CRC of nothing");
}

/* Random payloads under a good packed CRC, so both unpackers run on garbage. */
static void rnc_noise(void) {
    uint32_t seed = 0x5EEDu;
    for (unsigned version = 1; version <= 2; ++version)
        for (unsigned round = 0; round < 6000; ++round) {
            uint8_t noise[96];
            const size_t n = next_random(&seed) % sizeof noise;
            for (size_t i = 0; i < n; ++i)
                noise[i] = (uint8_t)next_random(&seed);
            Bytes stream = {0};
            rnc_header(&stream, version, 1u + next_random(&seed) % 512u,
                       (uint16_t)next_random(&seed), noise, n);
            uint8_t *copy = exact_copy(stream.data, stream.size), *owned;
            size_t size;
            (void)unpack(copy, stream.size, &owned, &size);
            free(owned);
            free(copy);
            free(stream.data);
        }
}

/* ---- sprite bundles ---- */

typedef struct {
    uint32_t w, h;
} Tile;

static size_t tile_bytes(uint32_t w, uint32_t h, unsigned tag) {
    const size_t area = (size_t)w * h;
    return tag ? area / 2 : area * 2 + area / 2;
}

/* One frame: a grid of the given tiles, every payload byte 0xFF. */
static Bytes bundle_of(unsigned cols, unsigned rows, unsigned width, unsigned height, unsigned tag,
                       const Tile *tiles, size_t tile_count) {
    Bytes b = {0};
    add16(&b, 1);
    add16(&b, 7);
    add32(&b, 0);
    add32(&b, 16);
    add8(&b, tag);
    bytes_add(&b, NULL, 3);
    add16(&b, cols);
    add16(&b, rows);
    add16(&b, width);
    add16(&b, height);
    for (size_t i = 0; i < tile_count; ++i) {
        add32(&b, tiles[i].w);
        add32(&b, tiles[i].h);
        for (size_t n = tile_bytes(tiles[i].w, tiles[i].h, tag); n; --n)
            add8(&b, 0xFFu);
    }
    return b;
}

static uint8_t *decode(const Bytes *b, int frame, int *w, int *h) {
    uint8_t *copy = exact_copy(b->data, b->size);
    *w = *h = -1;
    uint8_t *rgba = inst_sprite_decode_bundle(copy, b->size, frame, w, h);
    free(copy);
    return rgba;
}

static void bundle_shapes(void) {
    int w, h;
    for (unsigned tag = 0; tag < 2; ++tag) {
        const Tile one = {1, 1};
        Bytes b = bundle_of(1, 1, 1, 1, tag, &one, 1);
        uint8_t *rgba = decode(&b, INT_MIN, &w, &h);
        Test_Check(rgba && w == 1 && h == 1 && rgba[3] == (tag ? 0 : 255), "a 1x1 sprite");
        free(rgba);
        rgba = decode(&b, INT_MAX, &w, &h);
        Test_Check(rgba != NULL, "the frame wraps");
        free(rgba);
        for (size_t n = 0; n < b.size; ++n) {
            Bytes cut = {b.data, n, n};
            Test_Check(!decode(&cut, 0, &w, &h), "a cut bundle");
        }
        free(b.data);

        const Tile odd = {3, 5};
        b = bundle_of(1, 1, 20000, 10984, tag, &odd, 1);
        rgba = decode(&b, 0, &w, &h);
        Test_Check(rgba && w == 3 && h == 5, "a header larger than its tiles is clamped");
        free(rgba);
        free(b.data);
        b = bundle_of(1, 1, 0, 0, tag, &odd, 1);
        rgba = decode(&b, 0, &w, &h);
        Test_Check(rgba && w == 3 && h == 5, "a zero header takes the tiles");
        free(rgba);
        free(b.data);
    }

    const Tile ragged[] = {{5, 3}, {1, 1}, {1, 1}, {7, 2}};
    Bytes b = bundle_of(2, 2, 100, 100, 0, ragged, 4);
    uint8_t *rgba = decode(&b, 0, &w, &h);
    Test_Check(rgba && w == 8 && h == 3, "uneven tiles stay inside the canvas");
    free(rgba);
    free(b.data);

    const Tile wide[] = {{1024, 1}, {1, 1}};
    b = bundle_of(2, 1, 1, 1, 1, wide, 2);
    Test_Check(!decode(&b, 0, &w, &h), "a row wider than the limit");
    free(b.data);
    const Tile tall[] = {{1, 1024}, {1, 1}};
    b = bundle_of(1, 2, 1, 1, 1, tall, 2);
    Test_Check(!decode(&b, 0, &w, &h), "rows taller than the limit");
    free(b.data);
}

static void bundle_fields(void) {
    const Tile one = {2, 2};
    Bytes b = bundle_of(1, 1, 2, 2, 0, &one, 1);
    int w, h;
    Test_Check(!inst_sprite_decode_bundle(NULL, b.size, 0, &w, &h), "no bundle");
    Test_Check(!inst_sprite_decode_bundle(b.data, 0, 0, &w, &h), "no bytes");
    Test_Check(!inst_sprite_decode_bundle(b.data, b.size, 0, NULL, &h), "no width");
    Test_Check(!inst_sprite_decode_bundle(b.data, b.size, 0, &w, NULL), "no height");

    const struct {
        size_t at;
        unsigned bytes;
        uint32_t value;
        const char *what;
    } bad[] = {
        {0, 2, 0, "no frame"},
        {8, 4, UINT32_MAX, "a grid past the end"},
        {8, 4, 0x7FFFFFFFu, "a grid far past the end"},
        {12, 1, 2, "no such kind"},
        {16, 2, 0, "no column"},
        {16, 2, 65, "too many columns"},
        {18, 2, 0, "no row"},
        {18, 2, 0xFFFF, "too many rows"},
        {24, 4, 0, "a tile of no width"},
        {24, 4, 1025, "a tile too wide"},
        {24, 4, UINT32_MAX, "a tile of the widest number"},
        {28, 4, 0, "a tile of no height"},
        {28, 4, 1024, "a tile with no payload"},
    };
    Test_Check(b.size >= 32, "the headers to damage");
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        uint8_t *copy = exact_copy(b.data, b.size);
        for (unsigned k = 0; k < bad[i].bytes; ++k)
            copy[bad[i].at + k] = (uint8_t)(bad[i].value >> (8 * (bad[i].bytes - 1 - k)));
        Test_Check(!inst_sprite_decode_bundle(copy, b.size, 0, &w, &h), bad[i].what);
        free(copy);
    }
    /* A frame count past the table: only the slots the bytes hold are read. */
    b.data[0] = b.data[1] = 0xFF;
    uint8_t *copy = exact_copy(b.data, b.size);
    Test_Check(!inst_sprite_decode_bundle(copy, b.size, 65534, &w, &h), "a slot past the bytes");
    free(copy);
    free(b.data);
}

/* ---- ROM sprites ---- */

enum { TABLE = 0x28B244, ROM_BYTES = TABLE + 28, BANK = 0x1000 };

static void rom_sprites(void) {
    const Tile tile = {3, 3};
    Bytes bundle = bundle_of(1, 1, 3, 3, 0, &tile, 1);
    /* Clear opacity on the border pixels, so the monkey's matte has an outside to fill. */
    uint8_t *opacity = bundle.data + 32 + 18;
    memset(opacity, 0, 4);
    opacity[2] = 0xF0; /* the centre pixel */

    Bytes dir = {0}, types = {0}, bank = {0};
    add32(&dir, 2);
    add32(&dir, 16);
    add32(&dir, (uint32_t)(16 + bundle.size));
    add32(&dir, (uint32_t)(16 + bundle.size));
    bytes_add(&dir, bundle.data, bundle.size);
    add32(&types, 4);
    add32(&types, 2);
    add32(&types, INST_SPRITE_FRAG_TAG_MONKEY);
    add32(&types, 9);

    add32(&bank, 18);
    bytes_add(&bank, NULL, 64); /* words 1 to 16 */
    add32(&bank, 80);
    add32(&bank, (uint32_t)(80 + dir.size));
    add32(&bank, (uint32_t)(80 + dir.size + types.size));
    bytes_add(&bank, dir.data, dir.size);
    bytes_add(&bank, types.data, types.size);

    uint8_t *rom = calloc(ROM_BYTES, 1);
    Test_Check(rom != NULL, "memory for a ROM");
    memcpy(rom + BANK, bank.data, bank.size);
    put32(rom + TABLE + 24, 0x80000000u | (uint32_t)BANK);

    int w = 0, h = 0;
    uint8_t *rgba = inst_sprite_decode(rom, ROM_BYTES, INST_SPRITE_FRAG_TAG_MONKEY, 0, &w, &h);
    Test_Check(rgba && w == 3 && h == 3, "the monkey decodes");
    Test_Check(rgba[3] == 0 && rgba[0] == 0 && rgba[4 * 4 + 3] == 255, "matted outside only");
    free(rgba);
    Test_Check(!inst_sprite_decode(rom, ROM_BYTES, 9, 0, &w, &h), "an empty directory entry");
    Test_Check(!inst_sprite_decode(rom, ROM_BYTES, UINT32_MAX, 0, &w, &h), "no such sprite");
    Test_Check(!inst_sprite_decode(rom, ROM_BYTES - 1, INST_SPRITE_FRAG_TAG_MONKEY, 0, &w, &h),
               "a ROM that ends inside the table");
    Test_Check(!inst_sprite_decode(NULL, ROM_BYTES, 9, 0, &w, &h), "no ROM");
    Test_Check(!inst_sprite_decode(rom, 0, 9, 0, &w, &h), "no bytes");
    Test_Check(!inst_sprite_decode(rom, ROM_BYTES, 9, 0, NULL, &h), "no width");
    Test_Check(!inst_sprite_decode(rom, ROM_BYTES, 9, 0, &w, NULL), "no height");

    /* Every word of the bank, its directory and its type list at the far ends of its range. */
    const uint32_t poison[] = {0, 1, 17, 513, 0x7FFFFFFFu, 0x80000000u, UINT32_MAX};
    for (size_t at = 0; at + 4 <= bank.size; at += 4) {
        for (size_t i = 0; i < sizeof poison / sizeof poison[0]; ++i) {
            put32(rom + BANK + at, poison[i]);
            rgba = inst_sprite_decode(rom, ROM_BYTES, INST_SPRITE_FRAG_TAG_MONKEY, INT_MAX, &w, &h);
            free(rgba);
        }
        memcpy(rom + BANK + at, bank.data + at, 4);
    }
    const uint32_t banks[] = {0, ROM_BYTES, ROM_BYTES - 1, 0x3FFFFFFFu};
    for (size_t i = 0; i < 4; ++i) {
        put32(rom + TABLE + 24, banks[i]);
        Test_Check(!inst_sprite_decode(rom, ROM_BYTES, 9, 0, &w, &h), "a bank out of range");
    }
    free(rom);
    free(bank.data);
    free(dir.data);
    free(types.data);
    free(bundle.data);
}

/* ---- world sprite export and import ---- */

static InstWorldFile picture(uint32_t width, uint32_t height, uint8_t type, const uint8_t *extra,
                             size_t extra_size) {
    const size_t channels = type == INST_PNG_RGBA ? 4 : type == INST_PNG_RGB ? 3 : 1;
    uint8_t *const rows = calloc(channels * width, height);
    Test_Check(rows != NULL, "memory for a picture");
    InstPng png = {.width = width,
                   .height = height,
                   .depth = 8,
                   .type = type,
                   .stride = channels * width,
                   .rows = rows,
                   .extra = (uint8_t *)extra,
                   .extra_size = extra_size};
    uint32_t seed = width * 31u + height + type;
    for (size_t i = 0; i < png.stride * height; ++i)
        png.rows[i] = (uint8_t)next_random(&seed);
    InstWorldFile file = {0};
    Test_Check(inst_png_write(&png, &file.data, &file.size) == 0, "the picture writes");
    free(png.rows);
    return file;
}

/* Imports one picture: 0 and the bundle, or -1 with nothing. */
static int import_one(InstWorldFile file, uint8_t tag, uint8_t **bundle, size_t *size) {
    const InstWorldSpriteFiles in = {.id = 0xFFFF, .frames = 1, .tags = &tag, .file = &file};
    const int result = inst_world_sprite_import(&in, bundle, size);
    Test_Check(result == 0 ? *bundle && *size : !*bundle && !*size, "a bundle only on success");
    return result;
}

static void round_trip(uint32_t width, uint32_t height, uint8_t type, uint8_t tag) {
    InstWorldFile file = picture(width, height, type, NULL, 0);
    uint8_t *first = NULL, *second = NULL;
    size_t first_size = 0, second_size = 0;
    Test_Check(import_one(file, tag, &first, &first_size) == 0, "the picture imports");
    InstWorldSpriteFiles out;
    Test_Check(inst_world_sprite_export(first, first_size, &out) == 0 && out.id == 0xFFFF &&
                   out.frames == 1 && out.tags[0] == tag,
               "the bundle exports");
    Test_Check(import_one(out.file[0], tag, &second, &second_size) == 0, "and imports again");
    Test_Check(first_size == second_size && !memcmp(first, second, first_size), "byte for byte");
    inst_world_sprite_files_free(&out);
    free(file.data);
    free(first);
    free(second);
}

static void sprite_sizes(void) {
    for (uint8_t tag = 0; tag < 2; ++tag) {
        round_trip(1, 1, INST_PNG_RGBA, tag);
        round_trip(33, 31, INST_PNG_RGB, tag);
        round_trip(2048, 1, INST_PNG_RGBA, tag);
        round_trip(1, 2048, INST_PNG_RGBA, tag);
    }
    round_trip(1337, 777, INST_PNG_RGBA, 0);
    round_trip(419, 1999, INST_PNG_RGBA, 1);

    uint8_t *bundle = NULL;
    size_t size = 0;
    const struct {
        uint32_t w, h;
        uint8_t type, tag;
        const char *what;
    } bad[] = {
        {2049, 1, INST_PNG_RGBA, 0, "too wide for 64 tiles"},
        {1, 2049, INST_PNG_RGBA, 0, "too tall for 64 tiles"},
        {16, 16, INST_PNG_GRAY, 0, "a gray picture"},
        {1, 1, INST_PNG_RGBA, 2, "no such kind"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        InstWorldFile file = picture(bad[i].w, bad[i].h, bad[i].type, NULL, 0);
        Test_Check(import_one(file, bad[i].tag, &bundle, &size) == -1, bad[i].what);
        free(file.data);
    }
    InstWorldFile empty = {0};
    Test_Check(import_one(empty, 0, &bundle, &size) == -1, "an empty file");
    InstWorldFile file = picture(3, 3, INST_PNG_RGBA, NULL, 0);
    for (size_t n = 0; n < file.size; ++n) {
        InstWorldFile cut = {exact_copy(file.data, n), n};
        Test_Check(import_one(cut, 0, &bundle, &size) == -1, "a cut file");
        free(cut.data);
    }
    uint8_t tags[2] = {0, 0};
    InstWorldFile files[2] = {file, {0}};
    const size_t frames[] = {0, 4097, SIZE_MAX};
    for (size_t i = 0; i < 3; ++i) {
        const InstWorldSpriteFiles in = {.frames = frames[i], .tags = tags, .file = files};
        Test_Check(inst_world_sprite_import(&in, &bundle, &size) == -1, "a frame count");
    }
    InstWorldSpriteFiles in = {.frames = 2, .tags = tags, .file = files};
    Test_Check(inst_world_sprite_import(&in, &bundle, &size) == -1, "the second file is empty");
    in = (InstWorldSpriteFiles){.frames = 1, .tags = NULL, .file = files};
    Test_Check(inst_world_sprite_import(&in, &bundle, &size) == -1, "no kinds");
    in = (InstWorldSpriteFiles){.frames = 1, .tags = tags, .file = NULL};
    Test_Check(inst_world_sprite_import(&in, &bundle, &size) == -1, "no files");
    in = (InstWorldSpriteFiles){0};
    inst_world_sprite_files_free(&in);
    free(file.data);
}

static void export_refused(const uint8_t *bytes, size_t size, const char *what) {
    uint8_t *copy = exact_copy(bytes, size);
    InstWorldSpriteFiles out;
    Test_Check(inst_world_sprite_export(copy, size, &out) == -1, what);
    Test_Check(!out.file && !out.tags && !out.frames, "a refused bundle owns nothing");
    free(copy);
}

static void sprite_export_hostile(void) {
    InstWorldFile file = picture(17, 3, INST_PNG_RGBA, NULL, 0);
    uint8_t *bundle = NULL;
    size_t size = 0;
    Test_Check(import_one(file, 0, &bundle, &size) == 0 && size >= 32, "a bundle to damage");
    for (size_t n = 0; n < size; ++n)
        export_refused(bundle, n, "a cut bundle");
    Bytes long_one = {0};
    bytes_add(&long_one, bundle, size);
    add8(&long_one, 0);
    export_refused(long_one.data, long_one.size, "a trailing byte");
    free(long_one.data);
    /* Every byte of the headers: counts, offsets, kind, grid and first tile. */
    for (size_t at = 0; at < 32; ++at) {
        if (at == 2 || at == 3)
            continue; /* the id is free */
        uint8_t *copy = exact_copy(bundle, size);
        copy[at] ^= 0x80u;
        export_refused(copy, size, "a damaged header byte");
        free(copy);
    }
    free(bundle);
    free(file.data);
}

static void sprite_blocks(void) {
    Bytes entries[2] = {0};
    bytes_add(&entries[0], "plain", 5);
    Bytes sprites = pack_take(entries, 2);
    Bytes world = world_of(NULL, NULL, &sprites);
    uint8_t *owned = NULL;
    const uint8_t *block = NULL;
    size_t size = 0;
    Test_Check(inst_world_sprite_block(world.data, world.size, 0, &owned, &block, &size) == 0 &&
                   !owned && size == 5,
               "a plain entry");
    const size_t index[] = {1, 2, SIZE_MAX};
    for (size_t i = 0; i < 3; ++i)
        Test_Check(inst_world_sprite_block(world.data, world.size, index[i], &owned, &block,
                                           &size) == -1 &&
                       !owned,
                   "an empty or missing entry");
    Test_Check(inst_world_sprite_block(sprites.data, sprites.size, 0, &owned, &block, &size) == -1,
               "no root table");
    free(sprites.data);
    free(world.data);
}

/* ---- textures ---- */

static void texture_trip(unsigned bits, unsigned width, unsigned height, unsigned colors,
                         bool padding) {
    const size_t bytes = inst_texture_pixel_bytes(bits, width, height);
    const size_t row = inst_texture_row_bytes(bits, width), used = (size_t)width * bits / 8;
    uint8_t *pixels = malloc(bytes), *back = malloc(bytes), palette[512], palette_back[512];
    Test_Check(pixels && back, "memory for a texture");
    uint32_t seed = width + height + bits;
    for (size_t i = 0; i < bytes; ++i)
        pixels[i] = (uint8_t)next_random(&seed);
    for (size_t i = 0; i < sizeof palette; ++i)
        palette[i] = (uint8_t)next_random(&seed);
    for (unsigned y = 0; !padding && y < height; ++y) {
        size_t at = used;
        if ((size_t)width * bits % 8)
            pixels[y * row + at++] &= 0xF0u;
        memset(pixels + y * row + at, 0, row - at);
    }
    uint8_t *png = NULL;
    size_t size = 0;
    Test_Check(inst_texture_encode(bits, width, height, colors, pixels, colors ? palette : NULL,
                                   &png, &size) == 0,
               "the texture encodes");
    Test_Check(inst_texture_decode(bits, width, height, colors, png, size, back,
                                   colors ? palette_back : NULL) == 0,
               "and decodes");
    Test_Check(!memcmp(pixels, back, bytes) && !memcmp(palette, palette_back, 2 * (size_t)colors),
               "byte for byte");
    free(png);
    free(pixels);
    free(back);
}

static void texture_sizes(void) {
    texture_trip(4, 1337, 777, 16, false);
    texture_trip(8, 419, 1999, 0, false);
    texture_trip(16, 1, 4096, 0, false);
    texture_trip(32, 4096, 1, 0, false);
    Test_Check(!inst_texture_convertible(16, 20000, 10984, 0), "20000x10984 is past the limit");
    uint8_t pixel[8] = {0}, *png = NULL;
    size_t size = 0;
    Test_Check(inst_texture_encode(16, 20000, 10984, 0, pixel, NULL, &png, &size) == -1 && !png,
               "and is refused before a read");
    Test_Check(inst_texture_encode(8, 1, 1, 0, NULL, NULL, &png, &size) == -1, "no pixels");
    Test_Check(inst_texture_encode(8, 1, 1, 1, pixel, NULL, &png, &size) == -1, "no palette");
    Test_Check(inst_texture_decode(8, 1, 1, 1, pixel, sizeof pixel, pixel, NULL) == -1,
               "no palette to fill");
    Test_Check(inst_texture_decode(8, 1, 1, 0, NULL, 0, pixel, NULL) == -1, "no file");
    Test_Check(inst_png_stride(20000, 8, INST_PNG_RGBA) == 0 &&
                   inst_png_stride(UINT32_MAX, 8, INST_PNG_RGBA) == 0 &&
                   inst_png_stride(0, 8, INST_PNG_RGBA) == 0,
               "no stride for a width out of range");
}

/* ---- cases that carry the private chunk ---- */

static void private_sprites(void) {
    uint8_t *bundle = NULL;
    size_t size = 0;
    /* A 1 pixel wide kind 0 frame pads 15 columns of 3 bytes: 45 bytes a row. */
    const struct {
        size_t size;
        const char *what;
        uint8_t bytes[12];
        uint8_t tag;
    } bad[] = {
        {3, "too short for a count", {0, 0, 0}, 0},
        {4, "a count of the widest number", {0xFF, 0xFF, 0xFF, 0xFF}, 0},
        {4, "a count with no list", {0, 0, 0, 1}, 0},
        {8, "a pixel past the picture", {0, 0, 0, 1, 0, 0, 0, 1}, 0},
        {8, "a far pixel", {0, 0, 0, 1, 0xFF, 0xFF, 0xFF, 0xFF}, 0},
        {8, "a colour bit on an opacity frame", {0, 0, 0, 1, 0, 0, 0, 0}, 1},
        {5, "padding of the wrong size", {0, 0, 0, 0, 1}, 0},
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        InstWorldFile file = picture(1, 1, INST_PNG_RGBA, bad[i].bytes, bad[i].size);
        Test_Check(import_one(file, bad[i].tag, &bundle, &size) == -1, bad[i].what);
        free(file.data);
    }

    /* Low colour bits and padding the picture does not show survive a round trip. */
    uint8_t extra[4 + 4 + 45] = {0, 0, 0, 1, 0, 0, 0, 0};
    for (size_t i = 8; i < sizeof extra; ++i)
        extra[i] = (uint8_t)(i % 3 == 1 ? 15 : i);
    InstWorldFile file = picture(1, 1, INST_PNG_RGBA, extra, sizeof extra);
    uint8_t *second = NULL;
    size_t second_size = 0;
    Test_Check(import_one(file, 0, &bundle, &size) == 0, "a chunk that fits");
    InstWorldSpriteFiles out;
    Test_Check(inst_world_sprite_export(bundle, size, &out) == 0, "exports");
    Test_Check(import_one(out.file[0], 0, &second, &second_size) == 0, "imports");
    Test_Check(size == second_size && !memcmp(bundle, second, size), "byte for byte");
    inst_world_sprite_files_free(&out);
    free(file.data);
    free(bundle);
    free(second);
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "private")) {
        private_sprites();
        texture_trip(4, 1337, 77, 16, true);
        texture_trip(16, 419, 199, 0, true);
        texture_trip(32, 1, 1, 0, true);
        return 0;
    }
    rnc_headers();
    rnc_noise();
    bundle_shapes();
    bundle_fields();
    rom_sprites();
    sprite_sizes();
    sprite_export_hostile();
    sprite_blocks();
    texture_sizes();
    return 0;
}
