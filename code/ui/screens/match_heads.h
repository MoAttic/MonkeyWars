/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Where the model of the mode stands on the mode page and on the match options, for the game that draws it.
 */
#ifndef UI_SCREENS_MATCH_HEADS_H
#define UI_SCREENS_MATCH_HEADS_H

#include "ui/mwui_menu.h"

/**
 * Finds the box of the picture of the menu camera that draws the model of the mode large in the middle of the glass of the mode page.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box or a target with no pixels.
 */
int UI_MatchHeadPicture(float target_w, float target_h, MwuiRect *out);

/**
 * Finds the box of the picture of the menu camera that draws the head of the mode in the upper bay of the match options.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box or a target with no pixels.
 */
int UI_MatchBayHeadPicture(float target_w, float target_h, MwuiRect *out);

#endif
