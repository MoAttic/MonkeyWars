/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The light files of a made level, which the private baker wrote, read back byte for byte. The walls that they stand on, and the images
 * that the import makes of them. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "light_tiles_made.h"
#include "packaging/native/inst_light_image.h"
#include "packaging/native/inst_light_tiles.h"
#include "packaging/native/inst_light_walls.h"
#include "packaging/native/inst_png.h"

enum {
    FACES = 12,
    TEXELS = 18 * 12 + 5 * 12 + 9 * 2,
    PROBES = 5 * 3 * 4,
    BUILD_BYTES = 64 + 8 + 8 + 4,
    TILES_HEAD = 33 + 5 + 5 + 1 + 2 * BUILD_BYTES + 4,
    AIR_HEAD = 9 + 2 * (INST_LIGHT_AIR_HEAD + 4) + 4,
    STREAM_STEP = 31 /* a unit test has 100 ms */
};

/* ---- The files ---- */

static const int k_walls[3][2] = {{18, 12}, {5, 12}, {9, 2}};

/** Gives the texels that the baker packed. Texel 40 of the second build is another one. */
static void made_texels(uint8_t out[static TEXELS * INST_LIGHT_TEXEL], bool second)
{
    memset(out, 0, (size_t)TEXELS * INST_LIGHT_TEXEL);
    for (int i = 0; i < TEXELS; ++i) {
        uint8_t *at = out + (size_t)i * INST_LIGHT_TEXEL;
        const int x = i % 18, y = i / 18 % 12;
        at[0] = (uint8_t)(40 + 9 * x + (i * 7 % 3));
        at[1] = (uint8_t)(x > 9 ? 255 : 30 + 5 * y);
        at[2] = (uint8_t)(at[0] / 2);
        at[3] = (uint8_t)(x < 6 ? 255 : x < 9 ? 90 * (9 - x) - 60 : 0);
        at[6] = i > 250;
    }
    if (!second) return;
    out[40 * INST_LIGHT_TEXEL + 1] ^= 0xFF;
    out[40 * INST_LIGHT_TEXEL + 6] = 9;
}

static void made_probes(uint8_t out[static PROBES * INST_LIGHT_PROBE], bool second)
{
    for (int i = 0; i < PROBES; ++i) {
        const bool open = i % 7 != 3;
        out[(size_t)i * INST_LIGHT_PROBE] = open;
        for (int v = 1; v < INST_LIGHT_PROBE; ++v)
            out[(size_t)i * INST_LIGHT_PROBE + (size_t)v] = open ? (uint8_t)(i * 3 + v * 2 + (second && i > 50 && v == 4)) : 0;
    }
}

static void test_tiles(void)
{
    static uint8_t want[TEXELS * INST_LIGHT_TEXEL];
    InstLightTiles tiles;
    Test_Check(inst_light_tiles_open(k_tiles, sizeof k_tiles, &tiles), "the tiles of the baker are read");
    Test_Check(tiles.density == 2.0 && fabs(tiles.ceiling - 0.9) < 1e-15 && tiles.rows == 14, "the head has the level");
    Test_Check(tiles.named_count == 2 && strcmp(tiles.named[0].name, "key") == 0 && tiles.named[0].channel == 0 &&
                   strcmp(tiles.named[1].name, "far") == 0 && tiles.named[1].channel == 3,
               "the head names the lamps");
    Test_Check(tiles.build_count == 2 && strncmp(tiles.builds[0].source, "0123", 4) == 0 && strlen(tiles.builds[1].source) == 64 &&
                   tiles.builds[0].exposure == 1.7 && tiles.builds[1].exposure == 1.8 && tiles.builds[0].scale == 0.6 && tiles.builds[1].scale == 0.7,
               "the head names both builds");
    for (size_t build = 0; build < 2; ++build) {
        uint8_t *have = inst_light_tiles_unpack(&tiles, k_walls, 3, build);
        made_texels(want, build == 1);
        Test_Check(have && memcmp(have, want, sizeof want) == 0, "every texel is the one that was packed");
        free(have);
    }
    static const int wider[3][2] = {{18, 12}, {6, 12}, {9, 2}}, swapped[3][2] = {{12, 18}, {5, 12}, {9, 2}};
    Test_Check(!inst_light_tiles_unpack(&tiles, wider, 3, 0) && !inst_light_tiles_unpack(&tiles, swapped, 3, 0) &&
                   !inst_light_tiles_unpack(&tiles, k_walls, 2, 0) && !inst_light_tiles_unpack(&tiles, k_walls, 3, 2),
               "other walls and a build that is not there are refused");
}

static void test_air(void)
{
    static uint8_t want[PROBES * INST_LIGHT_PROBE];
    InstLightAir air;
    Test_Check(inst_light_air_open(k_air, sizeof k_air, &air) && air.build_count == 2 && air.probe_count == PROBES && air.along[0] == 5,
               "the air of the baker is read");
    for (size_t build = 0; build < 2; ++build) {
        uint8_t *have = inst_light_air_unpack(&air, build);
        made_probes(want, build == 1);
        Test_Check(have && memcmp(have, want, sizeof want) == 0, "every probe is the one that was packed");
        free(have);
    }
    Test_Check(!inst_light_air_unpack(&air, 2), "a build that is not there is refused");
}

/** Opens and unpacks the second build, which reads the whole stream. */
static bool reads_tiles(const uint8_t *bytes, size_t size)
{
    InstLightTiles tiles;
    uint8_t *have = inst_light_tiles_open(bytes, size, &tiles) ? inst_light_tiles_unpack(&tiles, k_walls, 3, tiles.build_count - 1) : nullptr;
    free(have);
    return have != nullptr;
}

static bool reads_air(const uint8_t *bytes, size_t size)
{
    InstLightAir air;
    uint8_t *have = inst_light_air_open(bytes, size, &air) ? inst_light_air_unpack(&air, air.build_count - 1) : nullptr;
    free(have);
    return have != nullptr;
}

/** Cuts a file short, at every place of its head, and breaks bytes of its stream. */
static void test_broken_file(const uint8_t *file, size_t size, size_t head, bool (*reads)(const uint8_t *bytes, size_t size))
{
    uint8_t *copy = malloc(size);
    Test_Check(copy != nullptr, "memory");
    Test_Check(reads(file, size), "the whole file is read");
    for (size_t part = 0; part < size; part += part < head ? 1 : STREAM_STEP) {
        uint8_t *cut = malloc(part + 1); /* so a read past the end shows under a sanitizer */
        Test_Check(cut != nullptr, "memory");
        memcpy(cut, file, part);
        Test_Check(!reads(cut, part), "a file that ends early is refused");
        free(cut);
    }
    static const size_t places[] = {0, 4};
    for (size_t i = 0; i < sizeof places / sizeof *places; ++i) {
        memcpy(copy, file, size);
        copy[places[i]] ^= 0xFF;
        Test_Check(!reads(copy, size), "another name or version is refused");
    }
    for (size_t i = head; i + 5 < size; i += STREAM_STEP) { /* the last bytes only close the stream */
        memcpy(copy, file, size);
        copy[i] ^= 0x5A;
        Test_Check(!reads(copy, size), "a broken stream is refused");
    }
    free(copy);
}

/* ---- The walls ---- */

/** The six sides of a room, each as four corners that turn counter clockwise seen from inside. */
static const double k_sides[6][4][3] = {
    {{0, 0, 0}, {0, 0, 8}, {8, 0, 8}, {8, 0, 0}}, {{0, 4, 0}, {0, 4, 8}, {8, 4, 8}, {8, 4, 0}},
    {{0, 0, 0}, {8, 0, 0}, {8, 4, 0}, {0, 4, 0}}, {{8, 0, 8}, {0, 0, 8}, {0, 4, 8}, {8, 4, 8}},
    {{0, 0, 8}, {0, 0, 0}, {0, 4, 0}, {0, 4, 8}}, {{8, 0, 0}, {8, 0, 8}, {8, 4, 8}, {8, 4, 0}}};

/** Makes the room with its sides in turn, from the first or from the last one. */
static void make_room(InstLightFace faces[static FACES], bool backwards)
{
    static const size_t corners[2][2][3] = {{{0, 1, 2}, {0, 2, 3}}, {{0, 2, 1}, {0, 3, 2}}};
    for (size_t i = 0; i < FACES; ++i) {
        const size_t side = backwards ? 5 - i / 2 : i / 2;
        faces[i].piece = (uint32_t)(i / 2);
        for (size_t c = 0; c < 3; ++c) /* the ceiling is a sheet like the floor, seen from its other side */
            memcpy(faces[i].corner[c], k_sides[side][corners[side == 1][i % 2][c]], sizeof faces[i].corner[c]);
    }
}

static void test_walls(void)
{
    static InstLightFace rooms[2][FACES];
    InstLightWalls walls[2], other;
    for (size_t n = 0; n < 2; ++n) {
        make_room(rooms[n], n == 1);
        Test_Check(inst_light_walls_make(rooms[n], FACES, 2.0, &walls[n]) && walls[n].count == 6, "two triangles of one plane are one wall");
    }
    for (size_t i = 0; i < 6; ++i) {
        const InstLightWall *wall = &walls[0].walls[i];
        const int small = wall->size[0] < wall->size[1] ? 0 : 1;
        Test_Check(wall->count == 2 && wall->size[!small] == 18 && wall->size[small] == (i < 2 ? 18 : 10),
                   "a wall has two texels a metre and a border");
        Test_Check(walls[1].order[i] == 5 - walls[0].order[i], "the order of the light file names the same wall in whatever order the pieces stand");
    }
    Test_Check(inst_light_walls_check(&walls[0]) == inst_light_walls_check(&walls[1]), "and so the walls have one check");
    Test_Check(inst_light_walls_make(rooms[0], FACES, 3.0, &other) && inst_light_walls_check(&other) != inst_light_walls_check(&walls[0]),
               "walls of other sizes have another check");
    inst_light_walls_free(&other);
    Test_Check(!inst_light_walls_make(rooms[0], FACES, 1e6, &other) && !other.walls, "a wall that fits no image is refused");
    inst_light_walls_free(&walls[0]);
    inst_light_walls_free(&walls[1]);
}

/* ---- The images ---- */

static void test_images(void)
{
    enum { WIDE = 61, HIGH = 40 };
    static const uint8_t types[] = {[1] = INST_PNG_GRAY, [3] = INST_PNG_RGB, [4] = INST_PNG_RGBA};
    static uint8_t pixels[WIDE * HIGH * 4];
    static const size_t channels[] = {1, 3, 4};
    for (size_t i = 0; i < sizeof channels / sizeof *channels; ++i) {
        const size_t stride = WIDE * channels[i], bytes = stride * HIGH;
        for (size_t at = 0; at < bytes; ++at) /* a slope, noise, and black */
            pixels[at] = (uint8_t)(at / stride < 15 ? at % stride + 3 * (at / stride) : at / stride < 25 ? at * 2654435761u >> 24u : 0u);
        size_t size = 0;
        uint8_t *file = inst_light_image_write(WIDE, HIGH, channels[i], pixels, &size);
        InstPng png;
        Test_Check(file && size < bytes / 2 && !inst_png_read(file, size, &png), "an image is small, and a PNG file");
        Test_Check(png.width == WIDE && png.height == HIGH && png.depth == 8 && png.type == types[channels[i]] &&
                       memcmp(png.rows, pixels, bytes) == 0,
                   "its pixels come back without a loss");
        inst_png_free(&png);
        free(file);
        Test_Check(!inst_light_image_write(0, HIGH, channels[i], pixels, &size) && !inst_light_image_write(WIDE, HIGH, 2, pixels, &size) && !size,
                   "an image without a size or with two channels is refused");
    }
}

int main(void)
{
    test_tiles();
    test_air();
    test_broken_file(k_tiles, sizeof k_tiles, TILES_HEAD, reads_tiles);
    test_broken_file(k_air, sizeof k_air, AIR_HEAD, reads_air);
    test_walls();
    test_images();
    return 0;
}
