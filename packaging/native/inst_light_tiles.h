/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LIGHT_TILES_H
#define INST_LIGHT_TILES_H
/**
 * @module The reader of the tracked light files: monkeywars.light-tiles/1 for the walls and monkeywars.light-air/1 for the light in the air. Both
 * give back every byte of the bake. The files state no wall. The caller makes the walls from the ROM of the player (inst_light_walls.h) and
 * gives their sizes here, in the order of inst_light_walls.
 *
 * The light of the first build of a level is there in full, and any other build says only what differs from it.
 *
 * NNNN.tiles, little endian: MTLT and the version 1. As doubles the texels for a metre and the ceiling. The rows of the image and the crc32
 * of the wall sizes, two words a wall. A byte with the count of the suns and live lamps, each as the length of its name, the name and its
 * channel. A byte with the count of the builds, each as the sha256 of its scene_index.bin in 64 letters, as doubles the exposure and the
 * scale of the light, and the crc32 of its texels. Then the size of the stream, and the stream.
 *
 * NNNN.air: MTLA and the version 1. A byte with the count of the builds, in the order of the tiles, each as the head of its
 * light-probes.bin from the origin to the scales, and the crc32 of its probes. Then the size of the stream, and the stream.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    INST_LIGHT_BUILDS = 8, /* the most builds of one level */
    INST_LIGHT_NAMED = 10, /* the most suns and live lamps */
    INST_LIGHT_NAME_BYTES = 64,
    INST_LIGHT_CHANNELS = 4,
    INST_LIGHT_TEXEL = 3 + INST_LIGHT_CHANNELS, /* bytes of a texel: red, green, blue and the visibility of four lamps */
    INST_LIGHT_PROBE = 37,                      /* bytes of a probe of light-probes.bin */
    INST_LIGHT_AIR_HEAD = 44                    /* bytes of light-probes.bin from the origin to the scales */
};

/** What stands before the stream of a tiles file. */
typedef struct {
    double density, ceiling;
    uint32_t rows, walls; /* the height of the image, and the crc32 of the wall sizes */
    struct {
        char name[INST_LIGHT_NAME_BYTES];
        uint8_t channel;
    } named[INST_LIGHT_NAMED];
    size_t named_count;
    struct {
        char source[65];
        double exposure, scale;
        uint32_t check;
    } builds[INST_LIGHT_BUILDS];
    size_t build_count;
    const uint8_t *stream; /* inside the file */
    size_t stream_size;
} InstLightTiles;

/** What stands before the stream of an air file. */
typedef struct {
    struct {
        uint8_t head[INST_LIGHT_AIR_HEAD];
        uint32_t check;
    } builds[INST_LIGHT_BUILDS];
    size_t build_count, probe_count;
    size_t along[3]; /* probes along each axis */
    const uint8_t *stream;
    size_t stream_size;
} InstLightAir;

/**
 * Reads the head of a tiles file.
 * @param bytes The file. It must outlive the head.
 * @param size Its length.
 * @param out Receives the head.
 * @return True for a whole file of this version whose numbers are in range.
 */
bool inst_light_tiles_open(const uint8_t *bytes, size_t size, InstLightTiles *out);

/** Reads the head of an air file, as inst_light_tiles_open does. */
bool inst_light_air_open(const uint8_t *bytes, size_t size, InstLightAir *out);

/**
 * Unpacks the texels of every wall for one build.
 * @param tiles The head.
 * @param walls Texels across and down of each wall, in the order of the file.
 * @param count Their number.
 * @param build Number of the build.
 * @return INST_LIGHT_TEXEL bytes for each texel, wall after wall, freed by the caller. nullptr when memory is gone or the texels are not
 *         those that were packed, as with other walls.
 */
uint8_t *inst_light_tiles_unpack(const InstLightTiles *tiles, const int (*walls)[2], size_t count, size_t build);

/**
 * Unpacks the light in the air for one build.
 * @param air The head.
 * @param build Number of the build.
 * @return The probes of light-probes.bin, freed by the caller, or nullptr as above.
 */
uint8_t *inst_light_air_unpack(const InstLightAir *air, size_t build);
#endif
