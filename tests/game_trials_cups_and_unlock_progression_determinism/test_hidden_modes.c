/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Time Trial and Frag Fest: the save flags that unlock them, their rows in the list of the Trials, the way into each, their maps
 * and their ends. The cartridge shows them once a loaded profile holds unlock group bit 1 and bit 2. */
#include "progression_fixture.h"
#include "FRONTEND/MENU_CHOICE/FRONTEND_INITPLAYMODEMENU.H"
#include "PORT/PLAYER_FLOW.H"
#include "ui/screens/title_state.h"
#include "WORLD/PLAYERPROFILE.H"

enum { GROUP_TIME_TRIAL = 1, GROUP_FRAG_FEST = 2, TIME_TRIAL_COUNT = 18, FRAG_FEST_COUNT = 36 };

/** The flag of the level count milestones in the first profile. */
static bool group(int bit) {
    return Defs_TestBit(&g_localPlayerProfiles[0].groupFlags, bit) == 1;
}

/** A won trial with the Minigame Icon reward adds an icon, and the icon that reaches a threshold unlocks its mode. Finished
 * levels unlock nothing by themselves. */
static void check_icons(void) {
    enum { ICON_TRIAL = 34 };
    static const int before[] = {TIME_TRIAL_COUNT - 1, FRAG_FEST_COUNT - 1};
    for (size_t i = 0; i < sizeof before / sizeof before[0]; i++) {
        Fixture_Boot(0);
        Fixture_Seat(0, 0);
        g_localPlayerProfiles[0].count = (u8)before[i];
        Test_Check(k_reward_codes[ICON_TRIAL] == 53 && Fixture_PlayTrial(MODE_ONE_PLAYER, ICON_TRIAL, true) == MOTECH_OK &&
                       g_localPlayerProfiles[0].count == before[i] + 1,
                   "the reward is a Minigame Icon");
        Test_Check(group(GROUP_TIME_TRIAL) && group(GROUP_FRAG_FEST) == (i == 1), "the earned icon unlocks its mode");
    }

    Fixture_Boot(0);
    Fixture_Seat(0, 0);
    for (int trial = 0; trial < ICON_TRIAL; trial++) {
        Defs_SetBitValue(g_localPlayerProfiles[0].levelFlags[0], trial, 1);
    }
    Test_Check(Fixture_PlayTrial(MODE_ONE_PLAYER, 0, true) == MOTECH_OK && !group(GROUP_TIME_TRIAL) && !group(GROUP_FRAG_FEST),
               "finished levels without icons unlock neither mode");
}

/** A won or lost one player trial sets the unlock bits from the Minigame Icons of the profile. */
static void check_milestones(void) {
    static const struct {
        int count;
        bool won, time_trial, frag_fest;
    } runs[] = {
        {TIME_TRIAL_COUNT - 1, true, false, false},
        {TIME_TRIAL_COUNT, true, true, false},
        {FRAG_FEST_COUNT - 1, true, true, false},
        {FRAG_FEST_COUNT, true, true, true},
        {FRAG_FEST_COUNT, false, false, false},
    };
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; i++) {
        Fixture_Boot(0);
        Fixture_Seat(0, 0);
        Test_Check(!group(GROUP_TIME_TRIAL) && !group(GROUP_FRAG_FEST), "a new profile has neither mode");
        g_localPlayerProfiles[0].count = (u8)runs[i].count;
        Test_Check(Fixture_PlayTrial(MODE_ONE_PLAYER, 0, runs[i].won) == MOTECH_OK, "a trial");
        Test_Check(group(GROUP_TIME_TRIAL) == runs[i].time_trial, "18 Minigame Icons unlock Time Trial");
        Test_Check(group(GROUP_FRAG_FEST) == runs[i].frag_fest, "36 Minigame Icons unlock Frag Fest");
    }
}

/** Both modes seat the first player as the cartridge does. */
static void check_entry(void) {
    Fixture_Boot(0);
    Frontend_SeatOnePlayer();
    Test_Check(g_gameSettings.controllerMode == MODE_TIMED && g_gameSettings.playerSettings[0].enabled == 1 &&
                   g_localPlayerProfiles[0].player >= 0,
               "Time Trial seats a profile");
    for (int flag = 0; flag < 20; flag++) {
        Test_Check(Player_TestAchievementFlag7(&g_localPlayerProfiles[0], flag) != 0,
                   "a new Time Trial profile has twenty character flags");
    }

    Fixture_Boot(0);
    g_currentStagePreset = &(Preset){0};
    Frontend_SeatCatalogPlayer();
    Test_Check(g_gameSettings.controllerMode == MODE_CAMPAIGN && g_gameSettings.playerSettings[0].enabled == 1 &&
                   g_localPlayerProfiles[0].player >= 0 && g_currentStagePreset == nullptr,
               "Frag Fest seats a profile with no stage preset");
}

/** Reads the map and checks that the stages before one are finished, that one is open and the rest are shut. */
static void check_stages(int next) {
    TrialsCatalog catalog;
    Fixture_ClearScreens();
    Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK, "the map is read");
    for (int trial = 0; trial < TRIALS; trial++) {
        const TrialStage expected = trial < next    ? TRIAL_STAGE_FINISHED
                                    : trial == next ? TRIAL_STAGE_PENDING
                                                    : TRIAL_STAGE_SHUT;
        Test_Check(catalog.stage[trial] == expected, "a stage opens by the progress of its own mode");
    }
}

/** A map opens stage by stage, a tap starts it, the last win ends the mode and Unlock All Trials opens every stage. */
static void check_mode(int mode) {
    Fixture_Boot(0);
    Fixture_Seat(0, 0);
    g_gameSettings.controllerMode = (u8)mode;
    check_stages(0);

    const MwuiAction tap = {.kind = MWUI_ACT_ACTIVATE, .id = TRIALS_ID_LEVEL_FIRST};
    Test_Check(G_MenuTrialsAction(TRIALS_OWNER_CATALOG, &tap) == MOTECH_OK &&
                   Fixture_TopScreen() == TRIALS_OWNER_MATCHUP && g_selectedLevelId == 0,
               "the open stage leads to its match");

    Test_Check(Fixture_PlayTrial(mode, 0, true) == MOTECH_OK, "a won stage");
    Test_Check(!Achieve_TrialOutcome()->ladder_done && !Achieve_TrialOutcome()->campaign_done, "the mode goes on");
    check_stages(1);

    Test_Check(Fixture_PlayTrial(mode, TRIALS - 1, false) == MOTECH_OK, "a lost last stage");
    Test_Check(!Achieve_TrialOutcome()->ladder_done && !Achieve_TrialOutcome()->campaign_done, "a loss ends nothing");
    Test_Check(Fixture_PlayTrial(mode, TRIALS - 1, true) == MOTECH_OK, "a won last stage");
    Test_Check(Achieve_TrialOutcome()->ladder_done == (mode == MODE_TIMED) &&
                   Achieve_TrialOutcome()->campaign_done == (mode == MODE_CAMPAIGN),
               "the last stage completes its own mode");

    Fixture_Option("g_unlockAllTrials", true);
    check_stages(TRIALS);
}

/** The places of the two modes in the list, and what the list holds before them. */
enum { PLACE_TIME_TRIAL = 2, PLACE_FRAG_FEST = 3, ALWAYS_LISTED = 2, EXTRA_MODES = 0x20000000 };

/** The rows of the list past those it always has. */
static int unlocked_rows(void) {
    TrialsList list;
    Test_Check(G_TrialsList(&list) == MOTECH_OK, "the list is read");
    return list.count - ALWAYS_LISTED;
}

/** Presses the row of a place on the list of the Trials. */
static int press_row(int place) {
    Fixture_ClearScreens();
    Test_Check(UI_ScreenOpen(TRIALS_OWNER_SUBMENU) == MOTECH_OK, "the list opens");
    const MwuiAction press = {.kind = MWUI_ACT_ACTIVATE, .id = TRIALS_ID_LIST_FIRST + place};
    return G_MenuTrialsAction(TRIALS_OWNER_SUBMENU, &press);
}

/** A mode has no row until a loaded profile or the EXTRA MODES cheat unlocks it. */
static void check_rows(void) {
    static const struct {
        int bit, rows;
    } flags[] = {{0, 0}, {GROUP_TIME_TRIAL, 1}, {GROUP_FRAG_FEST, 2}};
    for (size_t i = 0; i < sizeof flags / sizeof flags[0]; i++) {
        Fixture_Boot(0);
        Fixture_Seat(0, 0);
        Defs_SetBitValue(&g_localPlayerProfiles[0].groupFlags, flags[i].bit, 1);
        Test_Check(unlocked_rows() == flags[i].rows, "the unlock flags of a profile list their modes");
        for (int place = PLACE_TIME_TRIAL; place <= PLACE_FRAG_FEST; place++) {
            const bool shown = place - ALWAYS_LISTED < flags[i].rows;
            Test_Check(G_TrialsListDisabled(place) == !shown, "a locked mode cannot be chosen");
            if (!shown) {
                Test_Check(press_row(place) == MOTECH_ERR_NOT_FOUND && Fixture_TopScreen() == TRIALS_OWNER_SUBMENU &&
                               G_TrialsChoose(place) == MOTECH_ERR_NOT_FOUND,
                           "a locked mode is not entered");
            }
        }
        g_localPlayerProfiles[0].player = -1;
        Test_Check(unlocked_rows() == 0, "a profile no player loaded unlocks nothing");
    }

    Fixture_Boot(0);
    g_gameSettings.flags |= EXTRA_MODES;
    Test_Check(unlocked_rows() == 2, "EXTRA MODES shows both modes");
}

/** The main menu keeps the unlocks of a player loaded from a Controller Pak and drops those of a player made for the visit. */
static void check_main_menu(void) {
    Fixture_Boot(0);
    Fixture_InsertCard();
    Test_Check(IN_PakCheck(0) == IN_PAK_READY && Pak_PlayerRead(0, 0, (uint8_t *)&g_localPlayerProfiles[0]) == MOTECH_OK,
               "the card player loads");
    g_localPlayerProfiles[0].player = 0;
    g_localPlayerProfiles[0].fresh = 0;
    Defs_SetBitValue(&g_localPlayerProfiles[0].groupFlags, GROUP_FRAG_FEST, 1);
    G_MenuTitleEnter();
    Test_Check(unlocked_rows() == 2, "the main menu keeps a loaded player");

    Fixture_Boot(0);
    Frontend_SeatCatalogPlayer();
    Defs_SetBitValue(&g_localPlayerProfiles[0].groupFlags, GROUP_FRAG_FEST, 1);
    G_MenuTitleEnter();
    Test_Check(unlocked_rows() == 0, "the main menu drops a player of the visit");
}

/** A fresh game with both modes unlocked and a second seat the match before left taken. */
static void boot_unlocked(void) {
    Fixture_Boot(0);
    g_gameSettings.flags |= EXTRA_MODES;
    g_gameSettings.playerSettings[1].enabled = 1;
}

/** Time Trial goes to character select and back to the list. */
static void check_time_trial_row(void) {
    boot_unlocked();
    Test_Check(press_row(PLACE_TIME_TRIAL) == MOTECH_OK && Fixture_TopScreen() == TRIALS_NEXT_CHARACTER,
               "Time Trial asks for the fighter");
    Test_Check(g_gameSettings.controllerMode == MODE_TIMED && g_gameSettings.playerSettings[0].enabled == 1 &&
                   g_gameSettings.playerSettings[1].enabled == 0 && g_localPlayerProfiles[0].player >= 0,
               "one player is seated for Time Trial");
    Fixture_ClearScreens();
    Test_Check(G_PlayerFlowBeforeFighters() == MOTECH_OK && Fixture_TopScreen() == TRIALS_OWNER_SUBMENU,
               "back on character select returns to the list");
}

/** Frag Fest goes to its map, and each trial sets the fighter of the player. */
static void check_frag_fest_row(void) {
    boot_unlocked();
    Test_Check(press_row(PLACE_FRAG_FEST) == MOTECH_OK && Fixture_TopScreen() == TRIALS_OWNER_CATALOG,
               "Frag Fest opens its map");
    Test_Check(g_gameSettings.controllerMode == MODE_CAMPAIGN && g_gameSettings.playerSettings[0].enabled == 1 &&
                   g_gameSettings.playerSettings[1].enabled == 0,
               "one player is seated for Frag Fest");
    TrialsCatalog catalog;
    Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK &&
                   g_gameSettings.playerSettings[0].character == Fixture_LevelFighter(0),
               "the first trial sets the fighter");

    Test_Check(Fixture_PlayTrial(MODE_CAMPAIGN, 0, true) == MOTECH_OK, "a won stage");
    Fixture_ClearScreens();
    const MwuiAction tap = {.kind = MWUI_ACT_ACTIVATE, .id = TRIALS_ID_LEVEL_FIRST + 1};
    Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK && G_MenuTrialsAction(TRIALS_OWNER_CATALOG, &tap) == MOTECH_OK &&
                   Fixture_TopScreen() == TRIALS_OWNER_MATCHUP &&
                   g_gameSettings.playerSettings[0].character == Fixture_LevelFighter(1),
               "the chosen trial sets the fighter of its match");
}

void Test_HiddenModes(void) {
    check_rows();
    check_main_menu();
    check_time_trial_row();
    check_frag_fest_row();
    check_icons();
    check_milestones();
    check_entry();
    check_mode(MODE_TIMED);
    check_mode(MODE_CAMPAIGN);
}
