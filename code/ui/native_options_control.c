/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Control Options routing. The pages of Control Options (assign, configure and bindings) are rows pages of
 * native_options.c. What stays here is what the pause menu needs (its choice 12 is Control Options) and the player
 * the bindings page edits. */
#include "../game/include/TYPES.H"
#include "../game/include/PORT/NATIVE_OPTIONS.H"

enum { COMPACT_PLAYER_RESULT = 12 };

static int selected_player;

int NativeControlOptions_Gateway(int id)
{
    /* The pause and trials handlers still post 12; the switch resolves that archive page here. */
    if (id == COMPACT_PLAYER_RESULT) return OPT_PAGE_CONTROL;
    return NativeOptions_Gateway(id);
}

int NativeControlOptions_SelectedPlayer(void)
{
    return selected_player;
}

void NativeControlOptions_SetSelectedPlayer(int player)
{
    if (player >= 0 && player < 4) selected_player = player;
}
