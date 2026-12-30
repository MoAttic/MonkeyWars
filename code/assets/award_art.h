/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The art every award shares. A mod brings one PNG, and the program puts it on a metal octagon: once drawn flat for the grids
 * of the menus and the results, and once as a 3D plate for the bays. The cut corners set an award apart from a round medal of the
 * cartridge.
 */
#ifndef AWARD_ART_H
#define AWARD_ART_H

#include <stdint.h>

#include "assets/pack_model.h"
#include "assets/pack_png.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The side of a flat badge in pixels and its bytes. */
enum { AWARD_ART_SIDE = 32, AWARD_ART_BYTES = AWARD_ART_SIDE * AWARD_ART_SIDE * 4 };

/** The metals of the rim, in the order of k_metals of the achievement contract. */
typedef enum AwardMetal { AWARD_METAL_BRONZE, AWARD_METAL_STEEL, AWARD_METAL_GOLD, AWARD_METAL_COUNT } AwardMetal;

/** The pack path of the plate, a model the program carries. A pack or a mod that holds the same path takes its place. */
#define AWARD_ART_PLATE "models/award_plate.glb"

/** The pack path of the coin of a map medal, round with the materials of the plate, as the plate carried by the program. */
#define AWARD_ART_COIN "models/award_coin.glb"

/** Finds a metal by its name, which the contract has checked. */
AwardMetal AwardArt_Metal(const char *name);

/**
 * Draws a flat badge: the rim with light from the upper left, dark enamel in it and the picture over the enamel. Clear parts of the
 * picture show the enamel.
 * @param metal The rim.
 * @param picture The picture of any size, one with no pixels for none.
 * @param out Receives AWARD_ART_BYTES bytes, RGBA with the top row first and straight alpha.
 */
void AwardArt_Draw(AwardMetal metal, const Pack_Image *picture, uint8_t out[AWARD_ART_BYTES]);

/**
 * Draws the gold light that stands behind a new award, whole in the middle and clear at the edge.
 * @param out Receives AWARD_ART_BYTES bytes as AwardArt_Draw.
 */
void AwardArt_Glow(uint8_t out[AWARD_ART_BYTES]);

/** The side of the padlock picture in pixels and its bytes. It also stands large in a bay, so it is finer than a flat badge. */
enum { AWARD_ART_LOCKED_SIDE = 2 * AWARD_ART_SIDE, AWARD_ART_LOCKED_BYTES = AWARD_ART_LOCKED_SIDE * AWARD_ART_LOCKED_SIDE * 4 };

/**
 * Draws the picture of every award that is not earned: the octagon of a badge in dark steel with a padlock in it.
 * @param out Receives AWARD_ART_LOCKED_BYTES bytes, RGBA with the top row first and straight alpha.
 */
void AwardArt_Locked(uint8_t out[AWARD_ART_LOCKED_BYTES]);

/**
 * Loads the plate with a metal and a picture.
 * @param vfs The mounted layers.
 * @param metal The rim.
 * @param picture The pack path of the picture, or nullptr for bare enamel.
 * @param out Receives the model.
 * @return The statuses of Builtin_ModelLoad, or MOTECH_ERR_FORMAT for a plate that has not the materials rim, enamel and picture.
 */
int AwardArt_Plate(const MoTechVfs *vfs, AwardMetal metal, const char *picture, Pack_Model *out);

/** An image path that begins with this is the picture behind it as a face of the coin (AwardArt_Face). */
#define AWARD_ART_FACE "face:"

/**
 * Loads the coin of a map medal: a gold rim and the picture of the medal on both faces, named as a face.
 * @param vfs The mounted layers.
 * @param picture The pack path of the picture of the medal.
 * @param out Receives the model.
 * @return As AwardArt_Plate, and MOTECH_ERR_INVALID for no picture.
 */
int AwardArt_Coin(const MoTechVfs *vfs, const char *picture, Pack_Model *out);

/**
 * Makes a picture fit a round face. A texture filter mixes the colour of a clear texel into its neighbours, so each clear texel takes
 * the colour of the nearest opaque one. The clear area around the art turns opaque, so the art reaches the rim; a hole inside the
 * art stays clear. A picture with no opaque texel is left as it is.
 * @param picture RGBA with straight alpha, opaque from an alpha of 128.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no pixels, or MOTECH_ERR_NOMEM.
 */
int AwardArt_Face(Pack_Image *picture);

/**
 * Loads an image of a model: a face of the coin for a path that begins with AWARD_ART_FACE, and any other as Builtin_ImageLoad.
 * @param vfs The mounted layers.
 * @param path The pack path.
 * @param out Receives the pixels.
 * @return The statuses of Builtin_ImageLoad and AwardArt_Face.
 */
int AwardArt_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out);

#ifdef __cplusplus
}
#endif

#endif
