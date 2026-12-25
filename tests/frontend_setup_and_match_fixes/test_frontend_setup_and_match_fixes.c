/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_frontend_setup_and_match_fixes.c
 * @brief Rows, node ids and turn steps at the ends of the int range are refused or wrapped by the
 * setup, match, trials, equipment and bot configuration pages, over the real game library.
 */
#include <limits.h>

#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "PORT/MENU_SEAM.H"
#include "game/src/FRONTEND/MATCH/MATCH_INTERNAL.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"

/** A row below the first arena entry is no entry, down to the least int. */
static void check_setup_rows(void) {
    static const int rows[] = {INT_MIN, INT_MIN + MATCH_ROW_ENTRY - 1, -1,
                               0,       MATCH_ROW_ENTRY - 1,           INT_MAX};
    static const MwuiActionKind kinds[] = {MWUI_ACT_ACTIVATE, MWUI_ACT_FOCUS};

    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        Test_Check(Setup_Choose(rows[i]) == MOTECH_ERR_NOT_FOUND,
                   "a row that is no arena entry is refused");
    }
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        const MwuiAction action = {.kind = kinds[i], .id = INT_MIN};
        const int status = G_MenuMatchAction(MATCH_SCREEN_SCENARIO, &action);
        Test_Check(status == (kinds[i] == MWUI_ACT_FOCUS ? MOTECH_OK : MOTECH_ERR_NOT_FOUND),
                   "the arena page takes no stage from the least id");
    }
}

/** The mission tree owns no node at either end of the int range. */
static void check_trial_nodes(void) {
    static const int ids[] = {INT_MIN, -1, TRIALS_ID_LEVEL_FIRST - 1,
                              TRIALS_ID_LEVEL_FIRST + TRIALS_LEVEL_COUNT, INT_MAX};

    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = ids[i]};
        Test_Check(G_MenuTrialsAction(TRIALS_OWNER_CATALOG, &action) == MOTECH_ERR_NOT_FOUND,
                   "the mission tree refuses a node it does not own");
    }
}

/** The loadout page owns no row at either end of the int range. */
static void check_equipment_rows(void) {
    static EquipmentScreen screen;
    static const int ids[] = {INT_MIN, -1, UI_SELECT_ID_EQUIP_ROW - 1, INT_MAX};

    g_equipmentAndResultsScreen = &screen;
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = ids[i]};
        Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_EQUIPMENT, &action) == MOTECH_ERR_NOT_FOUND,
                   "the loadout page refuses a row it does not own");
    }
    g_equipmentAndResultsScreen = nullptr;
}

/** A turn of any size leaves the bot configuration page on one of the seated bots. */
static void check_bot_turns(void) {
    static const struct {
        int delta, bot;
    } turns[] = {{1, 2}, {-1, 0}, {-5, 2}, {5, 0}, {INT_MAX, 2}, {INT_MIN, 2}};

    for (int i = 0; i < 3; i++) {
        g_joinRequestEntries[i].id = 0;
    }
    for (size_t i = 0; i < sizeof turns / sizeof turns[0]; i++) {
        const MwuiAction action = {
            .kind = MWUI_ACT_ADJUST, .id = UI_SELECT_ID_JOIN_BOT, .delta = turns[i].delta};
        UI_SelectStateGet()->bot = 1;
        (void)G_MenuSelectAction(UI_SELECT_OWNER_JOIN, &action);
        Test_Check(UI_SelectStateGet()->bot == turns[i].bot,
                   "the bot turn wraps over the seated bots");
    }
}

int main(void) {
    check_setup_rows();
    check_trial_nodes();
    check_equipment_rows();
    check_bot_turns();
    return 0;
}
