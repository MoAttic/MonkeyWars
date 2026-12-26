/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_SMOKE_H
#define R_SMOKE_H
/**
 * @module The smoke that lingers after a blast: a plume of soft puffs that rise, swell and fade to nothing within four
 * seconds. All places and sizes are in game units.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    R_SMOKE_PLUMES = 32,
    R_SMOKE_PUFFS = 5, /* of one plume */
    R_SMOKE_MASK_SIZE = 64
};

typedef struct R_SmokePuff {
    float position[3];
    float radius;
    float alpha; /* 0 to 1 */
    float turn;  /* radians around the view direction */
} R_SmokePuff;

/** Drops every plume. */
void R_Smoke_Reset(void);
/**
 * Starts a plume at a blast. scale 1 is a small blast.
 * @return False for a value that is not finite, a scale not above 0, a blast that a young plume covers already and a
 * full pool: a live plume is never cut off to make room.
 */
bool R_Smoke_Spawn(const float position[3], float scale);
/** Passes time. A step that is not above 0 does nothing. */
void R_Smoke_Advance(float seconds);
/** Writes the puffs that show, up to capacity, and returns their number. */
size_t R_Smoke_Puffs(R_SmokePuff *out, size_t capacity);
/** The alpha of a puff of an age and a life in seconds: it swells from 0, then falls smoothly back to 0 at its life. */
float R_Smoke_Alpha(float age, float life);
/** The corners of a puff that faces a view with the unit vectors right and up, from the top left, clockwise. */
void R_Smoke_Corners(const R_SmokePuff *puff, const float right[3], const float up[3], float corners[4][3]);
/** The intensity image of a puff, R_SMOKE_MASK_SIZE squared bytes, a soft round cloud that is zero at its border. */
const uint8_t *R_Smoke_Mask(void);

#endif
