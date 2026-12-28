/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SCENE_LEVEL_LIGHT_H
#define SCENE_LEVEL_LIGHT_H
/**
 * @module The light of a level on its way from the pack to the screen. Reading it decodes four images and mixes three of them,
 * the longest work of a level load. The arena page asks for it ahead, a worker reads it while the glass of the bay stands, and
 * the load that follows finds it ready. One light is read at a time, so a flick through the arenas has a bound in memory.
 */
#include <stdbool.h>
#include <stdint.h>

/**
 * Asks for the light of a level and never waits. While another light is read the level has to be asked for again.
 * @param level The level.
 * @return True once Scene_ShowLight has nothing to read, also for a level without a light.
 */
bool Scene_LightReady(uint32_t level);

/**
 * Puts the light of a level on screen, or none for a level without one. It waits for a light that is not ready. A broken light
 * stops the game.
 * @param level The level.
 */
void Scene_ShowLight(uint32_t level);

/** Waits for the light being read and lets it go. Call it before the packs are mounted again and at the end. */
void Scene_DropLight(void);

#endif
