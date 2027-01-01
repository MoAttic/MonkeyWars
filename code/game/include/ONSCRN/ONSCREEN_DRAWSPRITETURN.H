/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ONSCRN_ONSCREEN_DRAWSPRITETURN_H
#define ONSCRN_ONSCREEN_DRAWSPRITETURN_H
/**
 * @module The icons of the match HUD that turn when their count changes: the skull, the monkey, the double skull and the
 * emblem. Each picture of the set stands for one authored frame.
 */
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "PORT/HUD_COUNTER.H"
#include "TYPES.H"
#include "renderer/r_public.h"

/** How often an icon turns through its set before it rests on the first picture. */
enum { HUD_TURN_ROUNDS = 4 };

/**
 * Draws an icon that turns. Its pictures fade into each other where animated textures fade (r_texAnimInterp), up to the one it
 * rests on.
 * @param resourceId Resource id of the set.
 * @param turned Thirtieths of the turn with the step of this tick, 0 on the tick that ends it.
 * @param images Pictures of the set, 1 or more.
 * @param mover The mover whose timer turns it.
 * @param place Where the picture goes and its scale.
 * @param rgba Tint, red in the top byte and alpha in the low byte.
 */
void OnScreen_DrawSpriteTurn(s32 resourceId, s32 turned, s32 images, const COverlay *mover, HudSpritePlace place, u32 rgba);

/**
 * Draws one image of a set on its way through others of the set.
 * @param handle Cache handle of the set.
 * @param index The image the animation stands on, which gives the size.
 * @param play The play, its images numbers of the set.
 * @param x Left edge.
 * @param y Top edge.
 * @param sx Horizontal scale of a texel.
 * @param sy Vertical scale of a texel.
 * @param rgba Tint, red in the top byte and alpha in the low byte.
 */
void Text_DrawTileGridPlay(void *handle, s32 index, const R_ImagePlay *play, f32 x, f32 y, f32 sx, f32 sy, u32 rgba);

#endif
