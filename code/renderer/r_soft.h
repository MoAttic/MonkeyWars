/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How far from the scene a clear effect starts to fade (R_ModelState.soft), in world units. A flat picture that faces the
 * eye would else end in a hard line where a wall or the floor cuts it.
 */
#ifndef R_SOFT_H
#define R_SOFT_H

#include <math.h>

#include "renderer/r_rig.h"

/** The fade of the smoke of a blast. Its puffs stand 0.8 metres before a wall that faces the eye, so there they show whole. */
static constexpr float R_SOFT_SMOKE = 0.75f * (float)R_RIG_UNITS_PER_METRE;
/** The longest fade of a sprite, and the radius up to which a sprite keeps its hard end. */
static constexpr float R_SOFT_SPRITE = 0.5f * (float)R_RIG_UNITS_PER_METRE;

/**
 * Gives the fade of a sprite that faces the eye. A spark or a puff of dust sits on the wall it hit and would fade away whole, so
 * a small sprite has none, and the fade grows with the sprite, so none pops while it swells.
 * @param radius Half the longer side of the sprite, in world units.
 * @return The fade, from 0 to R_SOFT_SPRITE.
 */
static inline float R_SoftSprite(float radius) { return fminf(fmaxf(radius - R_SOFT_SPRITE, 0.0f), R_SOFT_SPRITE); }

#endif
