/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SCENE_LEVEL_LOADS_H
#define SCENE_LEVEL_LOADS_H
/**
 * @module How often a level loaded, for a match, a flyover or the arena bay of a menu.
 */
#include <stdint.h>

/**
 * Counts the level loads since the program started, those of a level that was loaded before too.
 * @return The count.
 */
uint64_t Scene_LevelLoads(void);

#endif
