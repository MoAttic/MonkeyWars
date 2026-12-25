/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_TEXT_SHADOW_H
#define R_TEXT_SHADOW_H

#include <math.h>

/* The one drop shadow of UI and HUD text: a black copy of the line, down and to the right by one pixel
 * for every this many lines of the frame. It depends on the frame alone, so split screen panes, menus
 * and every aspect ratio share it. */
#define R_TEXT_SHADOW_LINES_PER_PIXEL 540.0f

/**
 * The drop shadow offset of a frame, the same across and down.
 * @param frame_height Height in target pixels of the frame the text is laid out in.
 * @return Whole target pixels, at least one.
 */
static inline float R_TextShadowOffset(float frame_height) {
    return fmaxf(1.0f, roundf(frame_height / R_TEXT_SHADOW_LINES_PER_PIXEL));
}

#endif
