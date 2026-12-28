/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ONSCRN_PACK_PICTURE_H
#define ONSCRN_PACK_PICTURE_H
/** @module The pictures of pack weapons on the HUD, by the picture numbers of assets/pack_arsenal.h. */
#include "TYPES.H"
#include "assets/pack_arsenal.h"

/** The longest side of a pack picture in reference pixels at scale 1, whatever its texels. */
enum { PACK_PICTURE_SIDE = 32 };

/**
 * Gives the size a picture is drawn at.
 * @param picture The picture number.
 * @param width Receives the width, 0 for a picture that does not load.
 * @param height Receives the height.
 */
void PackPicture_Size(s32 picture, s32 *width, s32 *height);

/**
 * Draws a picture as OnScreen_DrawSpriteResource draws a sprite.
 * @param picture The picture number.
 * @param x Left edge in reference pixels.
 * @param y Top edge.
 * @param scaleX Scale of the width.
 * @param scaleY Scale of the height.
 * @param rgba Tint, red in the top byte.
 * @return 1, or 0 for a picture that does not load.
 */
s32 PackPicture_Draw(s32 picture, f32 x, f32 y, f32 scaleX, f32 scaleY, u32 rgba);

/** Releases every loaded picture. */
void PackPicture_Shutdown(void);

#endif
