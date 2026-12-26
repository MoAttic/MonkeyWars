/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Where the heads of the arena page stand, for the game that draws them.
 */
#ifndef UI_SCREENS_MATCH_HEADS_H
#define UI_SCREENS_MATCH_HEADS_H

#include "ui/mwui_menu.h"

/**
 * Finds the box of the picture of the menu camera that draws the four heads of the arena page, so each head stands over its
 * chain at every window shape.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box or a target with no pixels.
 */
int UI_MatchHeadPicture(float target_w, float target_h, MwuiRect *out);

#endif
