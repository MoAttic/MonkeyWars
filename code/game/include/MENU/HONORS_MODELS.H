/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning badges of PLAYER AWARDS.
 */
#ifndef MENU_HONORS_MODELS_H
#define MENU_HONORS_MODELS_H

/**
 * Moves PLAYER AWARDS or CAREER STATS by the length of the tick (Honors_Step). Then draws the model of the badge under the cursor in the
 * bay of PLAYER AWARDS when it is earned, and every badge of the grid that turns. Draws nothing on any other page. Call it once a built
 * frame, after the world and the fighters of the bays, and move the page nowhere else, or its coins and its flat badges are of two
 * frames.
 */
void Menu_DrawHonorsModel(void);

#endif
