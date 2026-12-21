/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The prompt a menu shows one player: the steel cap of the device that plays that player's port. The game's menu code
 * calls these, so the header needs no SDL. */
#ifndef PROMPT_H
#define PROMPT_H

#include "steel_caps.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Fills *out with the cap that names glyph (an PromptGlyph) for the device that plays port (0..3): the primary bind
 * of the glyph's menu action in the table that port is sampled from, else the family's own cap. *noun (when not NULL)
 * is what the shown input is called. Returns 0 and fills nothing when no device plays the port. */
int input_player_prompt_cap(int port, int glyph, SteelCap *out, PromptNoun *noun);

/* The same for a prompt of the menu itself: the device that drives the menu now (the keyboard after a key press, else
 * Player 1's pad) and its primary bind. Always returns 1. */
int input_menu_prompt_cap(int glyph, SteelCap *out, PromptNoun *noun);

#ifdef __cplusplus
}
#endif
#endif
