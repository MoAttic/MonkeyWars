/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The light of the level on screen: the suns and live lamps of its profile, what the level adds to them and its baked
 * light. The level loader hands it over once, and the model renderer borrows it for each frame. A level without a profile has
 * none and keeps its rig (r_rig.h). A screen may change the level while a frame is open, so a light that leaves the screen
 * stays whole until the next frame begins.
 */
#ifndef R_LEVEL_LIGHT_H
#define R_LEVEL_LIGHT_H

#include <stdint.h>

#include "assets/pack_light.h"
#include "assets/pack_light_profile.h"
#include "renderer/r_draw.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What a wall shows: its place in the baked images and the mean colour of its texture. */
typedef struct R_WallSkin {
    float places[3][2]; /* of each corner in the images, from 0 to 1 */
    float paint[3];     /* linear */
    bool known;         /* false for a wall that is not drawn with the images */
} R_WallSkin;

/** What a look into the level meets. */
typedef struct R_LevelLook {
    float distance;  /* world units, the limit of the look without a wall */
    bool met;        /* a wall whose light is known. The rest is only filled then */
    float place[3];  /* world units */
    float normal[3]; /* unit length, toward the eye */
    float baked[3];  /* the light that the images hold there */
    float open[4];   /* what the walls let through of the light of each channel */
    float paint[3];  /* the mean colour of the texture, linear */
} R_LevelLook;

/** The light of one level, ready to draw with. */
typedef struct R_LevelLight {
    Pack_LightProfile profile;
    Pack_BakedLight bake;                          /* its images are empty here, the textures below hold them */
    uint32_t channels[PACK_LIGHT_NAMED_MAX];       /* the visibility channel of each light of the profile */
    R_TextureHandle light_texture, visibility_texture;
    /* The placed walls that were handed over, in world units, and one mark for each piece of the bake that is among them. */
    float (*walls)[3][3];
    R_WallSkin *skins; /* one for each wall */
    size_t wall_count, wall_capacity;
    uint8_t *walled;
    size_t walled_count;
    uint64_t serial;              /* counted from 1, another one for each level that came on screen */
    struct R_LevelLight *retired; /* the next one that waits for R_LevelLightSweep */
} R_LevelLight;

/**
 * Puts a level's light on screen in place of the last one. The exposure and the ceiling of the bake replace those of the
 * profile, since the baker solved them.
 * @param profile Profile. It is copied.
 * @param bake Bake of that profile. On success the renderer owns its memory and *bake is empty. On failure it is unchanged.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing argument or a bake without its images or its probes, MOTECH_ERR_FORMAT
 *         when the bake was made from another profile or misses the channel of a light, or MOTECH_ERR_NOMEM.
 */
int R_LevelLightSet(const Pack_LightProfile *profile, Pack_BakedLight *bake);

/** The level on screen has no profile. The light it had stays whole for the open frame until R_LevelLightSweep. */
void R_LevelLightClear(void);

/**
 * Frees every light that left the screen. The model renderer calls it where no frame holds one: as a frame begins and as it
 * shuts down.
 */
void R_LevelLightSweep(void);

/**
 * Borrows the light of the level on screen. It stays valid until the next frame begins, also when the level changes before.
 * @return The light, or null when the level has none.
 */
const R_LevelLight *R_LevelLightGet(void);

/**
 * Finds the baked piece of a placed prop of a cartridge level.
 * @param sector Entry of the scene index.
 * @param prop Number of the prop in its sector.
 * @return Its index in the bake counted from 1, or 0 without a bake or for a prop that it does not hold.
 */
uint32_t R_LevelLightPiece(uint32_t sector, uint32_t prop);

/**
 * Tells whether the walls of a piece are still to be handed over.
 * @param piece Index in the bake counted from 1, or 0.
 * @return True for a piece of the bake on screen that has no walls yet.
 */
bool R_LevelLightWallsWanted(uint32_t piece);

/**
 * Counts the pieces of the bake on screen whose walls are still to be handed over. Until none is left, a lamp may shine through
 * a wall that is missing.
 * @param all Receives the number of all pieces, or null.
 * @return The number that is missing.
 */
size_t R_LevelLightWallsLeft(size_t *all);

/**
 * Hands over the triangles of one placed piece. They hold light off bodies from then on.
 * @param piece Index in the bake counted from 1.
 * @param triangles Corners in world units.
 * @param skins What each triangle shows.
 * @param count Number of triangles.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a piece that is not wanted, or MOTECH_ERR_NOMEM.
 */
int R_LevelLightWallsAdd(uint32_t piece, const float (*triangles)[3][3], const R_WallSkin *skins, size_t count);

/**
 * Tells whether a wall stands between two points. A wall within a hand's breadth of either point does not count, as a lamp
 * hangs from one and a body leans on one.
 * @param light Light of the level, or null for one without walls.
 * @param from First point in world units.
 * @param to Second point.
 * @return True when a wall that was handed over crosses the line, from either side.
 */
bool R_LevelLightBlocked(const R_LevelLight *light, const float from[3], const float to[3]);

/**
 * Looks along a line to the first wall that was handed over.
 * @param light Light of the level, or null for one without walls.
 * @param from Its start in world units.
 * @param way Its direction, unit length.
 * @param limit How far to look.
 * @return What the look meets.
 */
R_LevelLook R_LevelLightLook(const R_LevelLight *light, const float from[3], const float way[3], float limit);

#ifdef __cplusplus
}
#endif

#endif
