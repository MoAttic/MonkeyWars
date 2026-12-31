/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Where the model of the mode stands on the mode page, on the match options and, for a Gauntlet, on the map page, for the game
 * that draws it.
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

/**
 * Finds the box of the picture of the menu camera that draws the model of the mode in the lower bay of the map page, where it stands
 * while GAUNTLET is chosen.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box or a target with no pixels.
 */
int UI_MatchGauntletPicture(float target_w, float target_h, MwuiRect *out);

/**
 * Finds how far the emblem of the mode has faded in through the glass of the lower bay of the map page. UI_MatchMapStep fades it.
 * @return 0 while there is none, then up to 1.
 */
float UI_MatchEmblemShare(void);

#endif
