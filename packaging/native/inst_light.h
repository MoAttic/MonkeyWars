/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LIGHT_H
#define INST_LIGHT_H
/**
 * @module Makes the pack ragewars-light from the tracked light files and the imported cartridge of the player. The files hold
 * brightness alone (inst_light_tiles.h). The walls come from the cartridge, and so does the colour of their light. The result
 * is the image form that the game reads (code/assets/pack_light.h), so a mod or an override of a level wins as before.
 */
#include <stddef.h>

/**
 * Writes the light of every level that has a tracked file.
 * @param pack_path The imported pack.
 * @param folder The tracked files: NNNN.tiles and NNNN.json, the light profile, for each level.
 * @param out_path The pack to write.
 * @param err Receives the reason of a failure.
 * @param capacity Size of err.
 * @return The number of levels written, or -1. Nothing is left at out_path then.
 */
int inst_light_build(const char *pack_path, const char *folder, const char *out_path, char *err, size_t capacity);
#endif
