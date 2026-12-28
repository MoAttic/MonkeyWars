/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The draw of the pack arena's level.glb, one player view at a time. */
#ifndef LEVEL_DRAW_H
#define LEVEL_DRAW_H

#include <stdint.h>

#include "level/level_build.h"
#include "renderer/r_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @param level The arena.
 * @return The files it was built from.
 */
const Pack_ArenaFile *Level_FileOf(const Level *level);

/**
 * Registers the models of an arena with the renderer, and with them their textures. The arena
 * registered last stays as it is.
 * @param level The arena.
 * @return MOTECH_OK or the negative MoTechStatus of the first model the renderer refused.
 */
int LevelDraw_Register(const Level *level);

/**
 * Draws the nodes of an arena that one view can see, the opaque parts first. An arena that is not
 * registered yet is registered first. A lift node stands where LevelThings_LiftGet puts it.
 * @param level The arena.
 * @param clip Projection times view of the player, column major, from game units to clip space.
 * @param far The view depth at which the fog ends, in game units. A node wholly past it is not
 * drawn.
 * @param view The viewport, scissor, fog and clock of the view. The rest of each draw state is set
 * here.
 * @return MOTECH_OK or the negative MoTechStatus of the first model or draw the renderer refused.
 */
int LevelDraw_View(const Level *level, const float clip[16], float far, const R_ModelState *view);

/** Releases the models of the arena drawn last. Called before that arena closes. */
void LevelDraw_Release(void);

#ifdef __cplusplus
}
#endif

#endif
