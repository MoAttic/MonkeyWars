/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The default names, cheats, character selection and option routers against indices outside their tables
 * and levels that are no number. */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "MENU/ITEMS/GAME_AND_PLAYER_OPTIONS.H"
#include "PORT/CHEATS.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/options_rows.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

extern int G_MenuOptionsSetLevel(int owner, int id, float level);
extern s32 g_hudReferenceViewportWidth;
extern void Items_SetDefaultPlayerName(u8 *record);
extern s32 Menu_CountCostumes(s32 player, s32 key);
extern bool Menu_PlayerIsChoosing(s32 player);
extern int Menu_ChoosePlayerCharacter(s32 player, s32 row);
extern int Menu_StepPlayerCostume(s32 player, s32 way);
extern int Menu_ConfirmPlayerCharacter(s32 player);
extern int Menu_ReopenPlayerCharacter(s32 player);
extern void Menu_RandomizeCharacterPreview(s32 player);
extern s32 Menu_CountPendingCharacterSelections(void);
extern void *g_characterSelectionMenu;

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

/** A default name over a kind byte of any value. */
static void check_default_names(void) {
    CPlayerOptions *record = calloc(1, sizeof *record);
    Test_Check(record != NULL, "memory");
    for (int kind = INT8_MIN; kind <= INT8_MAX; ++kind) {
        memset(record, 0, sizeof *record);
        record->controller = (s8)kind;
        Items_SetDefaultPlayerName((u8 *)record);
        if (kind >= 4)
            Test_Check(record->name[0] == 0 && record->name[7] == 0,
                       "a seat past the controllers keeps its name");
        else
            Test_Check(record->name[0] == 'p' && record->name[7] != 0 && record->name[8] == 0,
                       "every other kind takes a preset of eight");
    }
    free(record);
}

/** Cheats, costumes and the character selection with indices outside their tables and no selection
 * open. */
static void check_indices(void) {
    static const s32 bad[] = {INT_MIN, -1, CHEAT_COUNT, 1337, INT_MAX};

    g_gameSettings.flags = 0;
    Cheat_Reset();
    Test_Check(!Cheat_Enter(0) && !Cheat_Enter(UINT_MAX), "a wrong code opens nothing");
    Test_Check(Cheat_Enter(0x433) && Cheat_Total() == 40, "the code opens every cheat");
    for (size_t i = 0; i < COUNT_OF(bad); ++i) {
        Cheat_Set((int)bad[i], 1);
        Test_Check(!Cheat_IsOn((int)bad[i]) && Cheat_Locked((int)bad[i]),
                   "no such cheat is on or open");
        Test_Check(Cheat_Need((int)bad[i]) == 40, "no such cheat needs every achievement");
        Test_Check(g_gameSettings.flags == 0, "no such cheat changes a setting");
    }
    Cheat_Reset();
    Test_Check(Credits_Line(-1) == NULL && Credits_Line(INT_MIN) == NULL,
               "no line before the first");

    g_characterSelectionMenu = NULL;
    static const s32 players[] = {INT_MIN, -1, 0, 3, 4, INT_MAX};
    for (size_t i = 0; i < COUNT_OF(players); ++i) {
        const s32 player = players[i];
        Test_Check(!Menu_PlayerIsChoosing(player), "no selection, nobody chooses");
        Test_Check(Menu_ChoosePlayerCharacter(player, INT_MIN) == MOTECH_ERR_INVALID,
                   "no selection to choose in");
        Test_Check(Menu_StepPlayerCostume(player, 1) == MOTECH_ERR_INVALID, "no costume to step");
        Test_Check(Menu_ConfirmPlayerCharacter(player) == MOTECH_ERR_INVALID,
                   "no character to confirm");
        Test_Check(Menu_ReopenPlayerCharacter(player) == MOTECH_ERR_NOT_FOUND,
                   "no character to reopen");
        Menu_RandomizeCharacterPreview(player);
    }
    Test_Check(Menu_CountPendingCharacterSelections() == 0, "nothing pends");
    Test_Check(Menu_CountCostumes(INT_MIN, 0) == 1 && Menu_CountCostumes(-1, 0) == 1 &&
                   Menu_CountCostumes(4, 0) == 1 && Menu_CountCostumes(INT_MAX, INT_MIN) == 1,
               "a player outside the profiles has the first costume");
    Test_Check(Menu_CountCostumes(0, INT_MIN) >= 1 && Menu_CountCostumes(3, INT_MAX) >= 1,
               "an unknown character still has a costume");
}

/** The option pages refuse a missing action, an unknown page, a row outside the page and a level
 * that is no number. */
static void check_option_router(void) {
    static const int owners[] = {INT_MIN, -1, 0, 1337, INT_MAX};
    static const float levels[] = {NAN, -INFINITY, INFINITY, -0.001f, 1.001f, FLT_MAX};
    MwuiAction action = {0};

    for (size_t i = 0; i < COUNT_OF(owners); ++i) {
        Test_Check(G_MenuOptionsAction(owners[i], NULL) == MOTECH_ERR_NOT_FOUND,
                   "no page, no action");
        Test_Check(G_MenuOptionsAction(owners[i], &action) == MOTECH_ERR_NOT_FOUND, "no such page");
        Test_Check(G_MenuOptionsSetLevel(owners[i], 1, 0.5f) == MOTECH_ERR_NOT_FOUND,
                   "no such page to set");
    }
    for (int index = 0; index < Options_PageCount(); ++index) {
        const OptPage *page = Options_PageAt(index);
        const int ids[] = {INT_MIN, -1, 0, page->count + 1, INT_MAX};

        Test_Check(G_MenuOptionsAction(page->owner, NULL) == MOTECH_ERR_INVALID,
                   "a page needs an action");
        for (size_t i = 0; i < COUNT_OF(ids); ++i) {
            action.kind = MWUI_ACT_ACTIVATE;
            action.id = ids[i];
            if (ids[i] == OPT_TAB_ID && page->tab_count > 0)
                continue;
            Test_Check(G_MenuOptionsAction(page->owner, &action) == MOTECH_ERR_INVALID,
                       "no such row");
            Test_Check(G_MenuOptionsSetLevel(page->owner, ids[i], 0.5f) == MOTECH_ERR_INVALID,
                       "no such row to set");
        }
        action.kind = 1337;
        Test_Check(G_MenuOptionsAction(page->owner, &action) == MOTECH_ERR_INVALID, "no such kind");
        for (size_t i = 0; page->tab_count > 0 && i < COUNT_OF(levels); ++i)
            Test_Check(G_MenuOptionsSetLevel(page->owner, OPT_TAB_ID, levels[i]) ==
                           MOTECH_ERR_INVALID,
                       "no tab at that level");
    }
    Test_Check(Options_PageAt(INT_MIN) == NULL && Options_PageAt(Options_PageCount()) == NULL,
               "no page past the table");
}

int main(void) {
    check_default_names();
    check_indices();
    check_option_router();
    return 0;
}
