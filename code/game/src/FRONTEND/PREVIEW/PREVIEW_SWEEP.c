/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The sweep of a scenario over the 3D previews of character select and of the map page. It hands each page the action
 * the pointer makes when it moves onto a square, so a sweep loads and draws what a player who flicks through them does.
 */
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "MENU/MENU_MODELS.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/RUNNER_MATCH.H"
#include "assets/pack_cast.h"
#include "motech/status.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/select_state.h"

/**
 * Moves the cursor of the first player to the preview a running sweep asks for. Does nothing on a page with no previews.
 * @param owner The page on screen.
 */
void Preview_RunSweep(int owner) {
    const bool fighters = owner == UI_SELECT_OWNER_CHARACTER && Menu_PlayerIsChoosing(0);
    int place = 0;
    if (!fighters && owner != MATCH_SCREEN_MAPS) {
        return;
    }
    const int cast = UI_SELECT_ROSTER + Menu_OfferedPacks(); /* and the question mark after it */
    const int count = fighters ? cast + 1 : MATCH_ENTRY_ARENA + Match_StateGet()->arenas;
    if (!Runner_TakePreview(owner, count, fighters ? Menu_BayShows(0) : Menu_ArenaShown(), &place)) {
        return;
    }
    int row = 0;
    if (!fighters) {
        row = MATCH_ROW_ENTRY + place;
    } else if (place == cast) {
        row = UI_SELECT_ID_CHARACTER_RANDOM;
    } else if (place < UI_SELECT_ROSTER) {
        row = UI_SELECT_ID_CHARACTER_CELL + place;
    } else {
        row = UI_SELECT_ID_PACK_CELL + place - UI_SELECT_ROSTER;
        if (Menu_PackShow(place - UI_SELECT_ROSTER) != TRIALS_SHOW_OPEN) {
            return; /* its square is empty or grey, so no pointer moves onto it */
        }
    }
    const MwuiAction moved = {.kind = MWUI_ACT_FOCUS, .id = row};
    const int status = G_MenuAction(owner, &moved);
    if (status != MOTECH_OK) {
        G_Fatal("the page %d refuses row %d of a sweep: %s", owner, row, motech_status_name(status));
    }
}
