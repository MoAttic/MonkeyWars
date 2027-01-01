/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_IMAGE_PLAY_H
#define PORT_IMAGE_PLAY_H
/**
 * @module Animated textures that the game steps by a counter of its own: the blades of a gun, an effect sprite, an icon of
 * the HUD. The game names one image a frame. These functions tell the renderer how the counter got there, so every picture
 * between two frames can fade on the way (R_ImagePlay). They run one tick behind, as everything that moves does.
 */
#include "TYPES.H"
#include "renderer/r_public.h"

/** Frames built since the start. An animation notes it as it moves, so its draw knows whether it moved in the frame. */
extern u32 g_gameFrameCounter;

/**
 * Finds the way an animation made in the tick that runs.
 * @param place Where it stands at the end of the tick, counted in images from 0.
 * @param moved Images it moved in the tick.
 * @param first Receives the image it stood on when the tick began, 0 or more. The two after it are first + 1 and first + 2. The
 * caller turns the three into images of its texture.
 * @return The clock of the play with no images named. Its rate is 0 for an animation that stands still or runs too fast to
 * fade, whose one image shows whole.
 */
R_ImagePlay Image_PlayMoved(f32 place, f32 moved, s32 *first);

/**
 * Finds the way of a counter that turns by whole images thirty times a second.
 * @param count The counter after the step of this tick, 0 or more.
 * @param step Images it turns by.
 * @param since The share of a thirtieth since it last turned, from its own timer (Game_TimerShare).
 * @param first Receives the image as Image_PlayMoved gives it.
 * @return The clock of the play as Image_PlayMoved gives it.
 */
R_ImagePlay Image_PlayCounted(s32 count, s32 step, f32 since, s32 *first);

#endif
