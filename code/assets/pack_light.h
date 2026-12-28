/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The baked light of a level, motech.baked-light/1: the light of lamps, sky and bounce on every surface, the share
 * of each live light that the walls let through, and the weak light in the air for things that move. MonkeyWarsModInstaller
 * writes it. A cartridge level holds it in the pack ragewars-light and an imported level in its own pack.
 *
 * All light is linear and has no division by pi. A stored byte is the square root of the light over a scale. The reader is
 * strict: a missing, unknown or out of range member, a file of another size or a bake of another build of the level refuses
 * the whole bake.
 */
#ifndef PACK_LIGHT_H
#define PACK_LIGHT_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_texture.h"
#include "motech/light_style.h"
#include "motech/pack.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    PACK_LIGHT_NAMED_MAX = 10,        /* two suns and eight live lamps */
    PACK_LIGHT_NAME_BYTES = 64,       /* of a lamp or sun, with its end */
    PACK_LIGHT_FACES = 6,             /* +x, -x, +y, -y, +z, -z */
    PACK_LIGHT_DIGEST_BYTES = 65
};

/** The sector of every piece of an imported level. */
#define PACK_LIGHT_NO_SECTOR UINT32_MAX

/** One placed piece of the level: corner first_corner + k is that of index k of its model. */
typedef struct Pack_LightPiece {
    uint32_t sector; /* entry of the scene index, PACK_LIGHT_NO_SECTOR in an imported level */
    uint32_t prop;   /* packed props first and then static ones, or the node of level.glb */
    uint32_t object, variant;
    uint32_t first_corner;
    uint32_t corner_count;
} Pack_LightPiece;

/** The channel of the visibility image that belongs to one sun or live lamp. */
typedef struct Pack_LightChannel {
    char name[PACK_LIGHT_NAME_BYTES]; /* its name in the light profile */
    uint32_t channel;                 /* 0 red, 1 green, 2 blue, 3 alpha */
} Pack_LightChannel;

/** The grid of weak light in the air, in metres in the axes of the world. */
typedef struct Pack_LightProbes {
    float origin[3], step[3];
    uint32_t count[3];
    float sky_scale, bounce_scale;
    uint8_t *probes; /* 37 bytes each, x fastest, then y, then z */
} Pack_LightProbes;

/** The light from the six directions at one place, as a surface that faces each of them gets it. */
typedef struct Pack_LightCube {
    float sky[PACK_LIGHT_FACES][3];
    float bounce[PACK_LIGHT_FACES][3];
} Pack_LightCube;

/** The baked light of one level. */
typedef struct Pack_BakedLight {
    char profile[PACK_LIGHT_DIGEST_BYTES]; /* the light profile it was baked from, as its sha256 */
    float exposure;                        /* scales all light before the bend */
    float ceiling;                         /* linear, the brightest a surface shows */
    Pack_LightPiece *pieces;               /* sorted by sector, then prop */
    uint32_t piece_count;
    float (*corners)[2]; /* image coordinates, v 0 is the first row */
    uint32_t corner_count;
    Pack_Image light;  /* lamps, sky and bounce, weighed by the style and added */
    float light_scale; /* light = light_scale * stored * stored. Filter first and square after, and make no mipmaps. */
    Pack_Image visibility;
    Pack_LightChannel channels[PACK_LIGHT_NAMED_MAX];
    uint32_t channel_count;
    Pack_LightProbes air;
} Pack_BakedLight;

/**
 * Loads the baked light of a level.
 * @param vfs Mounted MoTech virtual file system.
 * @param level Level id.
 * @param style Style that weighs the parts of the light.
 * @param out Receives the light, empty on failure.
 * @param why Receives one line with the file and the reason on failure.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when the level has no bake, MOTECH_ERR_FORMAT for one that is broken or belongs to
 *         another build of the level, MOTECH_ERR_INVALID for a bad argument, or MOTECH_ERR_NOMEM.
 */
int Pack_BakedLightLoad(MoTechVfs *vfs, uint32_t level, const MoTechLightStyle *style, Pack_BakedLight *out, char *why,
                        size_t capacity);

/**
 * Releases a baked light and zeros the struct.
 * @param light Light to release.
 */
void Pack_BakedLightFree(Pack_BakedLight *light);

/**
 * Finds the corners of a placed piece.
 * @param light Baked light.
 * @param sector Sector of the piece, or PACK_LIGHT_NO_SECTOR.
 * @param prop Number of the piece.
 * @return The piece, or null for one that the bake does not hold, such as a hidden prop.
 */
const Pack_LightPiece *Pack_BakedLightPiece(const Pack_BakedLight *light, uint32_t sector, uint32_t prop);

/**
 * Finds the visibility channel of a sun or live lamp.
 * @param light Baked light.
 * @param name Its name in the light profile.
 * @return The channel from 0 to 3, or -1 for a name that the bake does not hold.
 */
int Pack_BakedLightChannel(const Pack_BakedLight *light, const char *name);

/**
 * Reads the weak light at a place: the eight probes around it, without those inside a wall. With none left it is that of the
 * nearest probe outside a wall. A place outside the grid takes its edge. A grid without such a probe holds no light.
 * @param air Grid as Pack_BakedLightLoad gives it, or null.
 * @param metres Place in metres.
 * @param out Receives the light, black when the grid holds none.
 */
void Pack_LightAirAt(const Pack_LightProbes *air, const float metres[3], Pack_LightCube *out);

/**
 * Reads the light of a cube for a surface.
 * @param faces Six colours of a Pack_LightCube.
 * @param normal Unit normal of the surface.
 * @param out Receives the light: the three faces the normal looks at, by the square of its components.
 */
void Pack_LightCubeFacing(const float faces[PACK_LIGHT_FACES][3], const float normal[3], float out[3]);

#ifdef __cplusplus
}
#endif

#endif
