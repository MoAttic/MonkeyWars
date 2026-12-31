/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Where the model of the mode stands on the mode page, on the match options and, for RANDOM and a Gauntlet, on the map page, for
 * the game that draws it.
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
 * Finds the box of the picture of the menu camera that draws the model of the mode in the lower window of the map page, where it stands
 * while RANDOM or GAUNTLET is chosen.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param out Receives the box.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null box or a target with no pixels, or MOTECH_ERR_NOT_FOUND while an arena is chosen.
 */
int UI_MatchEmblemPicture(float target_w, float target_h, MwuiRect *out);

/**
 * Finds how far the emblem of the mode has faded in through the glass of the lower window of the map page. UI_MatchMapStep fades it.
 * @return 0 while there is none, as for every arena, then up to 1.
 */
float UI_MatchEmblemShare(void);

#endif
