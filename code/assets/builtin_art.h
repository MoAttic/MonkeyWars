/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The art of the port that no cartridge holds, carried in the program: the question mark over the chain of the pack
 * arenas with its picture, and the steel and icons of the Controller Pak pages, all from code/assets/ui. A mounted pack or
 * mod that holds the same path takes its place.
 */
#ifndef BUILTIN_ART_H
#define BUILTIN_ART_H

#include "assets/pack_model.h"
#include "assets/pack_png.h"
#include "motech/pack.h"

/** The pack paths of the question mark and of the picture its model names. */
#define BUILTIN_MARK_MODEL "models/mystic_qmark.glb"
#define BUILTIN_MARK_PICTURE "textures/ui/mystic_qmark.png"

/**
 * Loads a model by its pack path: the file of the mounted layers, or the copy in the program when no layer holds it.
 * @param vfs The mounted layers.
 * @param path The pack path.
 * @param out Receives the model.
 * @return The statuses of Pack_ModelLoadPath.
 */
int Builtin_ModelLoad(const MoTechVfs *vfs, const char *path, Pack_Model *out);

/**
 * Loads a picture by its pack path: the file of the mounted layers, or the copy in the program when no layer holds it.
 * @param vfs The mounted layers.
 * @param path The pack path.
 * @param out Receives the picture.
 * @return The statuses of Pack_ImageLoad.
 */
int Builtin_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out);

#endif
