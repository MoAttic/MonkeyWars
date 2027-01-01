/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Time Trial and Frag Fest: the save flags that unlock them, the seating that enters them, their maps and their ends. The
 * cartridge shows their main menu rows once a profile holds unlock group bit 1 and bit 2. */
#include "progression_fixture.h"
#include "FRONTEND/MENU_CHOICE/FRONTEND_INITPLAYMODEMENU.H"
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

void Test_HiddenModes(void) {
    check_icons();
    check_milestones();
    check_entry();
    check_mode(MODE_TIMED);
    check_mode(MODE_CAMPAIGN);
}
