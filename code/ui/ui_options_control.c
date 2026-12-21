/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Control Options routing. The pages of Control Options (assign, configure and bindings) are rows pages of
 * ui_options.c. What stays here is what the pause menu needs (its choice 12 is Control Options) and the player
 * the bindings page edits. */
#include "../game/include/TYPES.H"
#include "../game/include/PORT/UI_OPTIONS.H"

enum { FRONTEND_PLAYER_SCREEN = 5, COMPACT_PLAYER_RESULT = 12 };

static int selected_player;

int UI_ControlOptions_Gateway(int id)
{
    /* The pause, trials, and archive handlers still post 5 or 12; route both superseded cartridge control screens to Player Options. */
    if (id == COMPACT_PLAYER_RESULT || id == FRONTEND_PLAYER_SCREEN) return OPT_PAGE_CONTROL;
    return UI_Options_Gateway(id);
}

int UI_ControlOptions_SelectedPlayer(void)
{
    return selected_player;
}

void UI_ControlOptions_SetSelectedPlayer(int player)
{
    if (player >= 0 && player < 4) selected_player = player;
}
