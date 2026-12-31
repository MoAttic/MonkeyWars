/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The art every award shares. An award is a round medal as those of the cartridge: 16 by 18 pixels, drawn flat in the grids of
 * the menus and the results, and turning as a coin with a metal rim. A picture of that size is a whole medal. A picture of any other
 * size, which a mod or a pack brings, is laid on a steel ball of that size.
 */
#ifndef AWARD_ART_H
#define AWARD_ART_H

#include <stdint.h>

#include "assets/pack_model.h"
#include "assets/pack_texture.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The size of a medal of the cartridge in pixels, which every award has, and its bytes. */
enum { AWARD_ART_WIDE = 16, AWARD_ART_HIGH = 18, AWARD_ART_BYTES = AWARD_ART_WIDE * AWARD_ART_HIGH * 4 };

/** The side of the light behind a new award in pixels and its bytes. */
enum { AWARD_ART_GLOW_SIDE = 32, AWARD_ART_GLOW_BYTES = AWARD_ART_GLOW_SIDE * AWARD_ART_GLOW_SIDE * 4 };

/** The metals of a rim: those of the achievement contract, and the dark steel of a medal that is not earned. */
typedef enum AwardMetal { AWARD_METAL_BRONZE, AWARD_METAL_STEEL, AWARD_METAL_GOLD, AWARD_METAL_DARK, AWARD_METAL_COUNT } AwardMetal;

/** The pack path of the coin, a model the program carries. A pack or a mod that holds the same path takes its place. */
#define AWARD_ART_COIN "models/award_coin.glb"

/** Finds a metal by its name, which the contract has checked. */
AwardMetal AwardArt_Metal(const char *name);

/**
 * Draws a flat medal.
 * @param picture The picture: a whole medal of AWARD_ART_WIDE by AWARD_ART_HIGH pixels, which is taken as it is, one of any other
 *        size, whose clear parts show the ball it is laid on, or one with no pixels for the bare ball.
 * @param out Receives AWARD_ART_BYTES bytes, RGBA with the top row first and straight alpha.
 */
void AwardArt_Medal(const Pack_Image *picture, uint8_t out[AWARD_ART_BYTES]);

/**
 * Turns a medal into that of an award that is not earned: the same picture in dark steel.
 * @param medal The medal, RGBA.
 */
void AwardArt_Lock(uint8_t medal[AWARD_ART_BYTES]);

/**
 * Draws the gold light that stands behind a new award, whole in the middle and clear at the edge.
 * @param out Receives AWARD_ART_GLOW_BYTES bytes, RGBA with the top row first and straight alpha.
 */
void AwardArt_Glow(uint8_t out[AWARD_ART_GLOW_BYTES]);

/** An image path that begins with one of these is the picture behind it as a face of the coin: the picture itself, the medal
 * AwardArt_Medal makes of it, and that medal after AwardArt_Lock. No path behind the last two is the bare ball. */
#define AWARD_ART_FACE "face:"
#define AWARD_ART_MEDAL "medal:"
#define AWARD_ART_LOCKED "locked:"

/** One face of a coin. */
typedef struct AwardFace {
    AwardMetal metal;                     /* its rim */
    char picture[PACK_IMAGE_PATH_BYTES]; /* a pack path behind one of the words above */
} AwardFace;

/** The most faces of one coin, which a draw names by number (R_ModelState variation). */
constexpr uint32_t AWARD_ART_FACES = 64;

/**
 * Loads a coin with one or more faces, each on both of its sides. A draw shows the face it names, so all badges of a page are one
 * model.
 * @param vfs The mounted layers.
 * @param faces The faces.
 * @param count How many, 1 to AWARD_ART_FACES.
 * @param out Receives the model.
 * @return The statuses of Builtin_ModelLoad, MOTECH_ERR_INVALID for no face or too many, MOTECH_ERR_NOMEM, or MOTECH_ERR_FORMAT for a
 *         coin that has not the materials rim, enamel and picture.
 */
int AwardArt_Coin(const MoTechVfs *vfs, const AwardFace *faces, uint32_t count, Pack_Model *out);

/**
 * Makes a picture fit a round face. A texture filter mixes the colour of a clear texel into its neighbours, so each clear texel takes
 * the colour of the nearest opaque one. The clear area around the art turns opaque, so the art reaches the rim; a hole inside the
 * art stays clear. A picture with no opaque texel is left as it is.
 * @param picture RGBA with straight alpha, opaque from an alpha of 128.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no pixels, or MOTECH_ERR_NOMEM.
 */
int AwardArt_Face(Pack_Image *picture);

/**
 * Loads an image of a model: a face of the coin for a path that begins with one of the words above, and any other as
 * Builtin_ImageLoad. The picture of an award that does not read leaves the bare ball, so one bad file of a mod spoils no other badge.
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
