/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LIGHT_TILES_H
#define INST_LIGHT_TILES_H
/**
 * @module The reader of a tracked light file, motech.light-tiles/1: how bright each texel of each wall is beside the light
 * that the cartridge gave it. The file states no wall, no size, no place and no colour of the cartridge. The caller makes the
 * walls from the ROM of the player (inst_light_walls.h) and gives their sizes and old colours here.
 *
 * MTLT, the version 1, the sha256 of the scene_index.bin that the light belongs to as 64 letters, then as floats the texels for
 * a metre, the exposure, the ceiling, the scale of the light and the step of the waves, the crc32 of the wall sizes (two words
 * a wall), and one probe for the air: six faces of sky and six of bounce. Then a byte with the count of the suns and live
 * lamps, each as the length of its name, the name and its channel. Then the size of the coded numbers, and those.
 *
 * The numbers are one stream of adaptive bits. For each wall it holds four planes in blocks of up to 16 by 16 cosines: the
 * brightness, and what red, green and blue miss after it. After all walls it holds the visibility of the live lamps, four
 * channels for each wall, without a loss. A stored value is the square root of the light over the scale, times 255.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    INST_LIGHT_NAMED = 10, /* the most suns and live lamps */
    INST_LIGHT_NAME_BYTES = 64,
    INST_LIGHT_CHANNELS = 4,
    INST_LIGHT_PROBE = 36 /* numbers of one probe: sky and bounce, six faces, three colours */
};

/** What stands before the coded numbers. */
typedef struct {
    char source[65];
    float density, exposure, ceiling, scale, step;
    uint32_t walls; /* the crc32 of the wall sizes */
    float probe[INST_LIGHT_PROBE];
    struct {
        char name[INST_LIGHT_NAME_BYTES];
        uint8_t channel;
    } named[INST_LIGHT_NAMED];
    size_t named_count;
    const uint8_t *stream; /* inside the file */
    size_t stream_size;
} InstLightTiles;

/** One wall and where its texels go in both images. */
typedef struct {
    int wide, high, left, top;
} InstLightTile;

/**
 * Reads the head of a light file.
 * @param bytes The file. It must outlive the head.
 * @param size Its length.
 * @param out Receives the head.
 * @return True for a whole file of this version whose numbers are in range.
 */
bool inst_light_tiles_open(const uint8_t *bytes, size_t size, InstLightTiles *out);

/**
 * Unpacks the texels of every wall.
 * @param tiles The head.
 * @param walls The walls, in their order.
 * @param count Their number.
 * @param look Gives the square root of the light of the cartridge at each texel of a wall. It is asked once for each wall in
 *             turn, and what it gave last may go at the next one. Null refuses the file.
 * @param context Handed to look.
 * @param width Texels in a row of both images.
 * @param light Receives red, green and blue of each texel, three bytes each. Texels outside of every wall are left alone.
 * @param open Receives the visibility, four bytes each.
 * @return True when the stream ended where the last wall did.
 */
bool inst_light_tiles_unpack(const InstLightTiles *tiles, const InstLightTile *walls, size_t count,
                             const float (*(*look)(void *context, size_t wall))[3], void *context, size_t width,
                             uint8_t *light, uint8_t *open);
#endif
