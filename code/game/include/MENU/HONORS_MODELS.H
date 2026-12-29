/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning medal, minigame icon and award of the HONORS pages.
 */
#ifndef MENU_HONORS_MODELS_H
#define MENU_HONORS_MODELS_H

/**
 * Draws the model of the badge under the cursor in its bay on N64 MEDALS, AWARDS or the CAREER CONSOLE. Draws nothing on any other
 * page and for a badge that is not earned. Call it once a built frame, after the world.
 */
void Menu_DrawHonorsModel(void);

#endif
