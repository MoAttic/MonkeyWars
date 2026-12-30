/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file loadouts.c
 * @brief Free and fixed weapon sets, locked and unlocked characters, and the arena, cup and trial
 * unlock steps.
 */
#include <string.h>

#include "harness.h"
#include "PORT/PLAYER_FLOW.H"
#include "ui/screens/match_ids.h"
#include "ui/screens/player_select.h"

enum { ARENAS = 36, FINAL_STAGE = 35 };

/** Turns every rack of the seated players and confirms them, and checks what goes into the match.
 */
static void check_weapon_sets(void) {
    static const s32 characters[] = {0, 5, 14, 17, 18};
    for (size_t c = 0; c < sizeof characters / sizeof characters[0]; c++) {
        const bool fixed = characters[c] >= 14;
        Harness_Fresh(POISON_A, 3);
        Harness_SeatHumans(2);
        g_gameSettings.playerSettings[0].character = (s8)characters[c];
        Harness_OpenRacks();
        Test_Check(g_seen.blocks == 1, "the racks take one block");
        const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[0];
        Test_Check(panel->mode == (fixed ? EQUIP_MODE_FIXED : EQUIP_MODE_FREE),
                   "three characters keep their own weapons");

        u8 preset[WEAPONS];
        memcpy(preset, g_gameSettings.playerSettings[0].weapons, sizeof preset);
        g_equipmentAndResultsScreen->panels[0].selection = 4;
        Equip_CycleEquipmentChoice(0, 1);
        Test_Check(Equip_ConfirmSelection(0) == MOTECH_OK && Equip_PlayerIsChoosing(1) &&
                       g_seen.blocks == 1,
                   "the first confirm waits for the second player");
        Test_Check(Equip_ReopenSelection(0) == MOTECH_OK && Equip_PlayerIsChoosing(0),
                   "a confirm is taken back");
        Test_Check(Equip_ReopenSelection(0) == MOTECH_ERR_NOT_FOUND &&
                       Equip_ConfirmSelection(2) == MOTECH_ERR_INVALID &&
                       Equip_ConfirmSelection(-1) == MOTECH_ERR_INVALID &&
                       Equip_ConfirmSelection(4) == MOTECH_ERR_INVALID,
                   "a seat with nothing to confirm is refused");
        Test_Check(Equip_ConfirmSelection(0) == MOTECH_OK &&
                       Equip_ConfirmSelection(1) == MOTECH_OK &&
                       g_equipmentAndResultsScreen == nullptr && g_seen.blocks == 0 &&
                       UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS,
                   "the last confirm releases the racks and opens the options");

        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[0];
        int owned = 0;
        for (int w = 0; w < WEAPONS; w++) {
            owned += record->weapons[w];
        }
        if (fixed) {
            Test_Check(memcmp(record->weapons, preset, sizeof preset) == 0,
                       "a fixed set goes into the match unchanged");
        } else {
            Test_Check(record->weapons[0] == 1 && record->loadout[0] == 0 && owned > 1 &&
                           owned <= 7,
                       "a free set holds the first item and at most one of each column");
        }
        Test_Check(g_gameSettings.playerSettings[2].enabled == 0, "no loadout seats a player");
    }
    static const u8 modes[] = {1, 4, 255};
    for (size_t i = 0; i < sizeof modes; i++) {
        Harness_Fresh(POISON_B, 3);
        Harness_SeatHumans(1);
        Test_Check(Equip_BeginSelection() == MOTECH_OK, "the loadout page opens");
        g_gameSettings.controllerMode = modes[i];
        Test_Check(Equip_ConfirmSelection(0) == MOTECH_ERR_INVALID && Equip_PlayerIsChoosing(0),
                   "a play mode with no loadout page confirms nothing");
    }
}

/** Opens the character page of Create Match and reads which roster rows are open. */
static void read_roster(bool open[UI_SELECT_ROSTER]) {
    static UI_SelectState shown;
    const MwuiAction one = {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_HUMANS};
    const MwuiAction go_on = {.kind = MWUI_ACT_ACTIVATE, .id = HEADCOUNT_ID_CONTINUE};
    const MwuiAction guest = {.kind = MWUI_ACT_ACTIVATE, .id = PlayerSelect_Id(0, PLAYER_ROW_GUEST)};
    Match_StateGet()->count = (Headcount){1, 1};
    Test_Check(G_PlayerFlowOpen(PLAYER_FLOW_MATCH) == MOTECH_OK &&
                   G_MenuPlayerFlowAction(HEADCOUNT_SCREEN, &one) == MOTECH_OK &&
                   G_MenuPlayerFlowAction(HEADCOUNT_SCREEN, &go_on) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == PLAYER_SELECT_OWNER &&
                   G_MenuPakAction(PLAYER_SELECT_OWNER, &guest) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_SCENARIO && Setup_Prepare() == MOTECH_OK,
               "Create Match lets the player pick a map");
    Test_Check(UI_ScreenClose(MATCH_SCREEN_SCENARIO) == MOTECH_OK &&
                   G_MenuOpenCharacterSelect() == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_CHARACTER,
               "and goes on to the character page");
    memset(&shown, 0, sizeof shown);
    G_SelectSnapshot(UI_SELECT_OWNER_CHARACTER, &shown);
    memcpy(open, shown.open, sizeof shown.open);
    const MwuiAction back = {.kind = MWUI_ACT_BACK};
    Test_Check(G_MenuSelectAction(UI_SELECT_OWNER_CHARACTER, &back) == MOTECH_OK &&
                   g_seen.blocks == 0,
               "back releases the character page");
}

static int count_open(const bool open[UI_SELECT_ROSTER]) {
    int count = 0;
    for (int i = 0; i < UI_SELECT_ROSTER; i++) {
        count += open[i];
    }
    return count;
}

/** A won final trial unlocks its character, three of a group unlock the fourth, and the character
 * page shows each step. */
static void check_character_unlocks(void) {
    static const struct {
        s8 character;
        s32 flag;
    } ladder[] = {{0, 17}, {5, 1}, {7, 8}};
    bool before[UI_SELECT_ROSTER];
    bool after[UI_SELECT_ROSTER];

    Harness_Fresh(POISON_A, 5);
    read_roster(before);
    Test_Check(count_open(before) < UI_SELECT_ROSTER, "a new profile has locked characters");

    Profile *profile = &g_localPlayerProfiles[0];
    g_gameSettings.controllerMode = 1;
    g_gameSettings.counters.humanWon = 1;
    g_gameSettings.playerSettings[0].character = 0;
    g_selectedLevelId = FINAL_STAGE - 1;
    Test_Check(Achieve_AwardCharacterCompletionUnlock(0) == -1,
               "a trial before the final one unlocks nothing");
    g_selectedLevelId = FINAL_STAGE;
    g_gameSettings.counters.humanWon = 0;
    Test_Check(Achieve_AwardCharacterCompletionUnlock(0) == -1, "a lost trial unlocks nothing");
    g_gameSettings.counters.humanWon = 1;
    Test_Check(Achieve_AwardCharacterCompletionUnlock(-1) == -1 &&
                   Achieve_AwardCharacterCompletionUnlock(4) == -1 &&
                   !Player_TestAchievementFlag7(profile, 17),
               "a seat with no profile unlocks nothing");

    for (size_t i = 0; i < sizeof ladder / sizeof ladder[0]; i++) {
        Test_Check(!Player_TestAchievementFlag7(profile, 11),
                   "the group stays locked until its third member");
        g_gameSettings.playerSettings[0].character = ladder[i].character;
        Test_Check(Achieve_AwardCharacterCompletionUnlock(0) == ladder[i].flag &&
                       Player_TestAchievementFlag7(profile, ladder[i].flag),
                   "the won final trial unlocks the character");
        Test_Check(Achieve_AwardCharacterCompletionUnlock(0) == -1, "an unlock is given once");
    }
    Test_Check(Player_TestAchievementFlag7(profile, 11),
               "three members unlock the group character");

    g_gameSettings.controllerMode = 0;
    read_roster(after);
    for (int i = 0; i < UI_SELECT_ROSTER; i++) {
        Test_Check(!before[i] || after[i], "an unlock locks no character again");
    }
    Test_Check(count_open(after) > count_open(before),
               "the unlocked characters open on the character page");
}

/** Every entry names one arena, and the Gauntlet of a category plays each stage once and then ends.
 */
static void check_arenas_and_cups(void) {
    bool seen[40] = {false};
    int arenas = 0;
    for (int category = 0; category < MATCH_CATEGORY_COUNT; category++) {
        const int entries =
            ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(category));
        for (int entry = 1; entry < entries; entry++) {
            Harness_Fresh(POISON_A, 9);
            Harness_SeatHumans(1);
            Harness_OpenOptions(category, entry);
            const s32 level = g_selectedLevelId;
            Test_Check(level >= 0 && level < 40 && !seen[level] && !ScenarioSetup_IsCupSelected() &&
                           ScenarioSetup_IsCupComplete() &&
                           ScenarioSetup_StartRandomCupStage() == 0,
                       "an entry plays its own arena and no cup");
            seen[level] = true;
            arenas++;
        }

        Harness_Fresh(POISON_B, 11u + (uint32_t)category);
        Harness_SeatHumans(1);
        Harness_OpenOptions(category, 0);
        bool played[40] = {false};
        int stages = 0;
        do {
            const s32 level = g_selectedLevelId;
            Test_Check(level >= 0 && level < 40 && !played[level], "a cup plays each stage once");
            played[level] = true;
            stages++;
            Test_Check(g_scenarioCupProgress.stages == stages && ScenarioSetup_IsCupSelected(),
                       "the cup counts its stages");
        } while (ScenarioSetup_StartRandomCupStage() != 0 && stages < 40);
        Test_Check(stages == entries - 1 && ScenarioSetup_IsCupComplete(),
                   "the cup ends after its last stage");
    }
    Test_Check(arenas == ARENAS, "the four categories hold every arena");

    static const int bad_rows[] = {MATCH_ROW_ENTRY - 1,
                                   MATCH_ROW_ENTRY + MATCH_CATEGORY_COUNT * MATCH_ENTRY_STRIDE,
                                   MATCH_ROW_ENTRY + MATCH_ENTRY_STRIDE - 1, INT32_MAX, -1};
    Harness_Fresh(POISON_A, 9);
    Test_Check(Setup_Prepare() == MOTECH_OK && UI_ScreenOpen(MATCH_SCREEN_SCENARIO) == MOTECH_OK,
               "the arena page is up");
    for (size_t i = 0; i < sizeof bad_rows / sizeof bad_rows[0]; i++) {
        Test_Check(Harness_Match(MATCH_SCREEN_SCENARIO, MWUI_ACT_ACTIVATE, bad_rows[i], 0) ==
                           MOTECH_ERR_NOT_FOUND &&
                       UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_SCENARIO,
                   "a row that is no arena starts nothing");
    }
}

/** A finished trial opens the one it leads to, never one past the map, and the cursor follows a
 * win. */
static void check_trial_unlocks(void) {
    Harness_Fresh(POISON_B, 13);
    g_gameSettings.controllerMode = 1;
    g_gameSettings.playerSettings[0].character = 0;
    for (s32 trial = 0; trial < TRIAL_CATALOGUE_COUNT; trial++) {
        Defs_SetBitValue(g_trialCatalogue.owned, trial, 1);
        Test_Check(Results_MarkLinkedTrialsAvailable(trial) == MOTECH_OK,
                   "a finished trial marks its links");
        for (s32 other = 0; other < TRIAL_CATALOGUE_COUNT; other++) {
            Test_Check(Defs_TestBit(g_trialCatalogue.pending, other) ==
                           (other >= 1 && other <= trial + 1),
                       "only the trials the finished ones lead to are open");
        }
    }
    for (int byte = 0; byte < TRIAL_CATALOGUE_BYTES; byte++) {
        Test_Check(byte < 4 || g_trialCatalogue.pending[byte] <= 0x0F,
                   "no link past the last trial is marked");
    }

    g_selectedLevelId = 3;
    g_gameSettings.counters.humanWon = 0;
    Test_Check(Results_SelectSuggestedTrial() == MOTECH_OK && g_trialCatalogue.selection == 3,
               "a loss stays on the trial");
    g_gameSettings.counters.humanWon = 1;
    Test_Check(Results_SelectSuggestedTrial() == MOTECH_OK && g_trialCatalogue.selection == 4,
               "a win moves to the next one");
    g_selectedLevelId = TRIAL_CATALOGUE_COUNT;
    Test_Check(Results_SelectSuggestedTrial() == MOTECH_OK && g_trialCatalogue.selection == 0,
               "no trial past the map");
}

void Loadouts_Run(void) {
    check_weapon_sets();
    check_character_unlocks();
    check_arenas_and_cups();
    check_trial_unlocks();
}
