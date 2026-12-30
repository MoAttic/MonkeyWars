/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_SMOKE_H
#define R_SMOKE_H
/**
 * @module The smoke that lingers after a blast: a plume of soft lumpy puffs that leaves the fire in its colour, cools to
 * grey, darkens to soot as the blast sprites of the cartridge do, and rises, swells and fades to nothing within four
 * seconds. All places and sizes are in game units.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    R_SMOKE_PLUMES = 32,
    R_SMOKE_PUFFS = 6, /* of one plume */
    R_SMOKE_MASK_SIZE = 64
};

/** The pictures of the smoke, R_SMOKE_MASK_SIZE squared intensity bytes each, zero along the border. */
typedef enum R_SmokeMask {
    R_SMOKE_MASK_BILLOW, /* a lumpy cloud, bright on its lumps */
    R_SMOKE_MASK_STROKE, /* a round one, whose middle row is the profile of a soft line */
    R_SMOKE_MASKS
} R_SmokeMask;

typedef struct R_SmokePuff {
    float position[3];
    float radius;
    float alpha; /* 0 to 1 */
    float turn;  /* radians around the view direction */
} R_SmokePuff;

/** What one plume shows. */
typedef struct R_SmokeCloud {
    float origin[3];
    float light[3], dark[3]; /* its colour where the picture is full and where it ends, 0 to 1 */
    size_t puff_count;       /* at least 1 */
    R_SmokePuff puffs[R_SMOKE_PUFFS];
} R_SmokeCloud;

/** Drops every plume. */
void R_Smoke_Reset(void);
/** The scale of the plume an effect type leaves, by the size of its sprite on the cartridge. 0 for one that leaves none. */
float R_Smoke_BlastScale(unsigned type);
/**
 * Starts a plume at a blast. scale 1 is a small blast.
 * @return False for a value that is not finite, a scale not above 0, a blast that a young plume covers already and a
 * full pool: a live plume is never cut off to make room.
 */
bool R_Smoke_Spawn(const float position[3], float scale);
/** Passes time. A step that is not above 0 does nothing. */
void R_Smoke_Advance(float seconds);
/** Writes the plumes that show, up to capacity, and returns their number. */
size_t R_Smoke_Clouds(R_SmokeCloud *out, size_t capacity);
/** The alpha of a puff of an age and a life in seconds: it swells from 0, then falls smoothly back to 0 at its life. */
float R_Smoke_Alpha(float age, float life);
/** The share of its alpha a puff keeps at a depth before the eye: none up close, so no puff is cut off by the near plane or
 * covers the whole view, and all of it from a few steps away. */
float R_Smoke_NearShare(float depth);
/** How far a puff is drawn toward the eye, by its depth and that of its blast: a puff behind the blast would stand in the
 * wall or the floor that was hit, so it is shown just before that. */
float R_Smoke_Pull(float depth, float blast_depth);
/** The corners of a puff that faces a view with the unit vectors right and up, from the top left, clockwise. */
void R_Smoke_Corners(const R_SmokePuff *puff, const float right[3], const float up[3], float corners[4][3]);
/** A picture of the smoke, made once. */
const uint8_t *R_Smoke_Mask(R_SmokeMask kind);

#endif
