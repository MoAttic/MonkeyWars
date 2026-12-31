/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Finds the platforms of a level that hang over a floor: a floating slab, a bridge, a walkway, a ramp. They are pieces of
 * the still level like any wall, so nothing in the files marks them. A platform has a bottom that looks down over open air onto a
 * floor, a top close above that bottom, and an outline that is open on a side at least. The ceiling of a room has the first two as
 * well, where a storey lies on it, but walls close its outline.
 */
#ifndef R_LEVEL_HANG_H
#define R_LEVEL_HANG_H

#include "renderer/r_level_light.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Finds the platforms among the walls that were handed over.
 * @param light Light of the level.
 * @param out Receives the platforms, released with R_LevelHangsFree. Empty on failure.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
int R_LevelHangsFind(const R_LevelLight *light, R_LevelHangs *out);

/**
 * Releases platforms and leaves them empty.
 * @param hangs The platforms.
 */
void R_LevelHangsFree(R_LevelHangs *hangs);

#ifdef __cplusplus
}
#endif

#endif
