/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The art of the port that no cartridge holds, carried in the program: the question mark over the chain of the pack
 * arenas with its picture, the veiled totem that stands over an empty chain while there is no pack arena, the skins of the cuts of a
 * split fighter, the engraved weapons of the loadout page and the awards of Rage Wars and the port with their badges and plate, all
 * from code/assets/ui. A mounted pack or mod
 * that holds the same path of a picture or a model takes its place.
 */
#ifndef BUILTIN_ART_H
#define BUILTIN_ART_H

#include "assets/pack_model.h"
#include "assets/pack_png.h"
#include "motech/pack.h"

/** The pack paths of the question mark and of the picture its model names. */
#define BUILTIN_MARK_MODEL "models/mystic_qmark.glb"
#define BUILTIN_MARK_PICTURE "textures/ui/mystic_qmark.png"
/** The pack path of the veiled totem. */
#define BUILTIN_TOTEM_PICTURE "textures/ui/unexcavated_2_veiled_totem.png"
/** The pack path of the flat question mark of a random arena on a map. */
#define BUILTIN_RANDOM_PICTURE "textures/ui/random_mark.png"
/** The pack paths of what the cut of a split fighter shows: flesh round a bone, the inside of a machine and embers. */
#define BUILTIN_FLESH_PICTURE "textures/gibs/flesh.png"
#define BUILTIN_METAL_PICTURE "textures/gibs/metal.png"
#define BUILTIN_EMBER_PICTURE "textures/gibs/ember.png"
/** What the pack path of an engraved weapon starts with, before its name and ".png". */
#define BUILTIN_WEAPON_PICTURES "textures/ui/weapons/"

/**
 * Loads a model by its pack path: the file of the mounted layers, or the copy in the program when no layer holds it.
 * @param vfs The mounted layers.
 * @param path The pack path.
 * @param out Receives the model.
 * @return The statuses of Pack_ModelLoadPath.
 */
int Builtin_ModelLoad(const MoTechVfs *vfs, const char *path, Pack_Model *out);

/**
 * Tells whether the program carries a picture.
 * @param path The pack path.
 * @return True for a path that Builtin_ImageLoad gives without any layer.
 */
bool Builtin_HasImage(const char *path);

/**
 * Loads a picture by its pack path: the file of the mounted layers, or the copy in the program when no layer holds it.
 * @param vfs The mounted layers, or nullptr for the copy in the program.
 * @param path The pack path.
 * @param out Receives the picture.
 * @return The statuses of Pack_ImageLoad.
 */
int Builtin_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out);

/**
 * Gives an achievement file of the program (motech/achievement.h).
 * @param game "ragewars" or "monkeywars".
 * @param size Receives its bytes.
 * @return The file, which has no end mark.
 */
const void *Builtin_Awards(const char *game, size_t *size);

#endif
