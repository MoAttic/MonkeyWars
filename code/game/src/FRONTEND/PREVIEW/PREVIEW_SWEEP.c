/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The sweep of a scenario over the 3D previews of character select and of the arena page. It hands each page the action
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

extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern int ScenarioSetup_CategoryToList(int category);

/**
 * Counts the entries of one category of the arena page, its Gauntlet first.
 * @param category The category, from 0.
 * @return The number of entries.
 */
static int category_entries(int category) {
    return ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(category));
}

/**
 * Finds the row of a preview of the arena page, the categories of the cartridge first and then the pack arenas.
 * @param place The place, from 0.
 * @return The row.
 */
static int arena_row(int place) {
    for (int category = 0; category < MATCH_CATEGORY_COUNT; category++) {
        const int entries = category_entries(category);
        if (place < entries) {
            return MATCH_ROW_ENTRY + category * MATCH_ENTRY_STRIDE + place;
        }
        place -= entries;
    }
    return MATCH_ROW_PACK + place;
}

/**
 * Counts the previews of the arena page.
 * @return The entries of every category and the pack arenas.
 */
static int arena_count(void) {
    int count = Match_StateGet()->packs;
    for (int category = 0; category < MATCH_CATEGORY_COUNT; category++) {
        count += category_entries(category);
    }
    return count;
}

/**
 * Moves the cursor of the first player to the preview a running sweep asks for. Does nothing on a page with no previews.
 * @param owner The page on screen.
 */
void Preview_RunSweep(int owner) {
    const bool fighters = owner == UI_SELECT_OWNER_CHARACTER && Menu_PlayerIsChoosing(0);
    int place = 0;
    if (!fighters && owner != MATCH_SCREEN_SCENARIO) {
        return;
    }
    const int cast = UI_SELECT_ROSTER + Menu_OfferedPacks(); /* and the question mark after it */
    const int count = fighters ? cast + 1 : arena_count();
    if (!Runner_TakePreview(owner, count, fighters ? Menu_BayShows(0) : Menu_ArenaShown(), &place)) {
        return;
    }
    int row = 0;
    if (!fighters) {
        row = arena_row(place);
    } else if (place == cast) {
        row = UI_SELECT_ID_CHARACTER_RANDOM;
    } else if (place < UI_SELECT_ROSTER) {
        row = UI_SELECT_ID_CHARACTER_CELL + place;
    } else {
        row = UI_SELECT_ID_PACK_CELL + place - UI_SELECT_ROSTER;
        if (!Pack_CastOpen((size_t)(place - UI_SELECT_ROSTER)) || Menu_PackShut(place - UI_SELECT_ROSTER)) {
            return; /* it has no square or a grey one, so no pointer moves onto it */
        }
    }
    const MwuiAction moved = {.kind = MWUI_ACT_FOCUS, .id = row};
    const int status = G_MenuAction(owner, &moved);
    if (status != MOTECH_OK) {
        G_Fatal("the page %d refuses row %d of a sweep: %s", owner, row, motech_status_name(status));
    }
}
