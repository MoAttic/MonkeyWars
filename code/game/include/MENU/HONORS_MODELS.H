/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning badge of PLAYER AWARDS and the fighter of CAREER STATS.
 */
#ifndef MENU_HONORS_MODELS_H
#define MENU_HONORS_MODELS_H

/**
 * Draws the model of the badge under the cursor in the bay of PLAYER AWARDS. Draws nothing on any other page and for a badge that is
 * not earned. Call it once a built frame, after the world.
 */
void Menu_DrawHonorsModel(void);

/** Stands the most played fighter in the bay of CAREER STATS while the page is on top. Call it once an authored frame. */
void Menu_StepCareerFighter(void);

#endif
