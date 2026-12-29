/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Where the models of the modes stand on the map page and on the match options, for the game that draws them.
 */
#ifndef UI_SCREENS_MATCH_HEADS_H
#define UI_SCREENS_MATCH_HEADS_H

#include "ui/mwui_menu.h"

/**
 * Finds the box of the picture of the menu camera that draws a head of the map page, the head in its middle.
 * @param category The category of the head.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box, a target with no pixels or no such category.
 */
int UI_MatchHeadPicture(int category, float target_w, float target_h, MwuiRect *out);

/**
 * Finds the box of the picture of the menu camera that draws the head of the mode in the upper bay of the match options.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box or a target with no pixels.
 */
int UI_MatchBayHeadPicture(float target_w, float target_h, MwuiRect *out);

/**
 * Finds the box of the picture of the menu camera that draws the question mark of the pack arenas beside the heads, the
 * mark in its middle.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box or a target with no pixels.
 */
int UI_MatchMarkPicture(float target_w, float target_h, MwuiRect *out);

#endif
