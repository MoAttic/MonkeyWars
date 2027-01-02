/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The light of the level on screen: the suns and live lamps of its profile, what the level adds to them and its baked
 * light. Any thread makes it from its files, the level loader puts it on screen, and the model renderer borrows it for each
 * frame. A level without a profile has none and keeps its rig (r_rig.h). A screen may change the level while a frame is open,
 * so a light that leaves the screen stays whole until the next frame begins.
 *
 * The images of a light are the largest textures of a level. The lights that left last are kept for a player who goes back and
 * forth between arenas, as many as the budget holds, and the others give their textures back.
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
    uint32_t piece;     /* its piece of the bake, counted from 1. R_LevelLightWallsAdd sets it */
} R_WallSkin;

/**
 * A box around some of the walls of one piece, or around some of the pieces, which stand in a row. The boxes form a tree in the
 * order of a walk: the first half of a box follows it, and next leads past all that it holds.
 */
typedef struct R_WallBox {
    float low[3], high[3]; /* world units, a little wider than the walls */
    uint32_t first, count; /* the first of its walls or pieces and their number */
    uint32_t next;
} R_WallBox;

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

/** The platforms of a level that hang over a floor (r_level_hang.h). */
typedef struct R_LevelHangs {
    uint32_t *of; /* for each piece of the bake the number of its platform, counted from 1, or 0 */
    float *drops; /* for each platform how far the lowest floor lies under its bottom, world units */
    size_t count; /* platforms. Pieces that touch are one */
} R_LevelHangs;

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
    R_WallBox *boxes; /* the trees of the pieces, one after the other, with the room of the walls */
    size_t box_count;
    /* One tree over the trees of the pieces, so a line passes by the pieces that are far from it. */
    R_WallBox *tops;
    uint32_t *roots; /* the first box of each piece, in the order of the tops */
    size_t top_count, top_capacity;
    size_t topped; /* how many of the boxes the tops hold. The pieces past them are walked one after the other */
    uint8_t *walled;
    size_t walled_count;
    R_LevelHangs hangs;
    size_t hangs_walls;        /* how many walls there were when the platforms were found */
    size_t frame_walls;        /* how many there were when the last frame began */
    uint64_t serial;           /* counted from 1, another one each time a level came on screen */
    uint32_t level;            /* the level it belongs to */
    size_t bytes;              /* what its images, corners and pieces take in memory and on the GPU */
    struct R_LevelLight *next; /* the one that left the screen before it */
} R_LevelLight;

/**
 * Makes a level's light and registers its images. Safe on any thread. The exposure and the ceiling of the bake replace those of
 * the profile, since the baker solved them.
 * @param level The level.
 * @param profile Profile. It is copied.
 * @param bake Bake of that profile. On success the light owns its memory and *bake is empty. On failure it is unchanged.
 * @param out Receives the light, for R_LevelLightShow or R_LevelLightFree.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing argument or a bake without its images or its probes, MOTECH_ERR_FORMAT
 *         when the bake was made from another profile or misses the channel of a light, or MOTECH_ERR_NOMEM.
 */
int R_LevelLightMake(uint32_t level, const Pack_LightProfile *profile, Pack_BakedLight *bake, R_LevelLight **out);

/**
 * Puts a light on screen in place of the last one.
 * @param light A light of R_LevelLightMake, which the renderer owns from then on.
 */
void R_LevelLightShow(R_LevelLight *light);

/**
 * Puts the light of a level that left the screen back on it.
 * @param level The level.
 * @return False when no light of that level is kept. Nothing changed then.
 */
bool R_LevelLightShowKept(uint32_t level);

/**
 * Tells whether the light of a level is on screen or kept, so nobody has to read it.
 * @param level The level.
 * @return True for one that is there.
 */
bool R_LevelLightHeld(uint32_t level);

/**
 * Frees a light that was never on screen, and its textures. Call it on the thread that builds the frames.
 * @param light A light of R_LevelLightMake, or null.
 */
void R_LevelLightFree(R_LevelLight *light);

/** The level on screen has no profile. The light it had is kept, whole for the open frame at least. */
void R_LevelLightClear(void);

/**
 * Sets how much the lights that left the screen may take together, in memory and on the GPU. None is kept before the first call.
 * @param bytes The budget.
 */
void R_LevelLightBudget(size_t bytes);

/** Lets go of every kept light at the next sweep, and of the one on screen once it leaves, for packs that are mounted again. */
void R_LevelLightForget(void);

/**
 * Frees the lights that left the screen longest ago until the others fit the budget. The model renderer calls it as a frame
 * begins, where no frame holds one.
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
 * @param triangles Corners in world units, counter clockwise as seen from the side that shows.
 * @param skins What each triangle shows.
 * @param count Number of triangles.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a piece that is not wanted, or MOTECH_ERR_NOMEM.
 */
int R_LevelLightWallsAdd(uint32_t piece, const float (*triangles)[3][3], const R_WallSkin *skins, size_t count);

/**
 * Takes the pieces that were handed over since the last call into the tree over all pieces. Every line finds them before that too,
 * only slower. The model renderer calls it as it fills the lights of a frame.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM. The tree then holds the pieces that it held before.
 */
int R_LevelLightWallsFollow(void);

/**
 * Finds the platforms again once walls were added. It waits until all walls are there, or for a frame that brings none, since a
 * wall that is missing may be the floor under a platform. The model renderer calls it as it fills the lights of a frame.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM. The level has no platforms then.
 */
int R_LevelLightHangsFollow(void);

/**
 * Finds the first wall on a line, from either side.
 * @param light Light of the level.
 * @param from Start of the line in world units.
 * @param to Its end.
 * @param wall Receives the wall, counted from 1, or 0 when the line meets none.
 * @return The place of the wall as a share of the line, or 1.
 */
float R_LevelLightMeet(const R_LevelLight *light, const float from[3], const float to[3], uint32_t *wall);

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
 * Tells the same as R_LevelLightBlocked for a line that hardly moved since it was last asked about. The wall that held it off
 * then is tried first, for it most likely still does.
 *
 * @param light Light of the level, or null for no walls.
 * @param from Start of the line, in world units.
 * @param to End of the line.
 * @param wall The wall that held the line off, counted from 1, or 0. Receives the one that does now, or keeps its value.
 * @return True when a wall holds the line off. Any number in wall gives the same answer.
 */
bool R_LevelLightBlockedAgain(const R_LevelLight *light, const float from[3], const float to[3], uint32_t *wall);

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
