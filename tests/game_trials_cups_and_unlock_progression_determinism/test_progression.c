/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The trial ladder of 36 trials and the four cup ladders. */
#include <string.h>

#include "progression_fixture.h"
#include "ui/screens/pause_ids.h"
#include "qcommon/com_rng.h"

extern s32 Achieve_CountEarnedAchievements(s32 index);

/** Taps a trial once. */
static int press_trial(int trial) {
    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = TRIALS_ID_LEVEL_FIRST + trial};
    return G_MenuTrialsAction(TRIALS_OWNER_CATALOG, &action);
}

/** The map before the given trial is played: every earlier one finished, this one open, the rest
 * shut. */
static void check_map(int next) {
    TrialsCatalog catalog;
    Fixture_ClearScreens(); /* the map opens */
    Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK, "the map is read");
    for (int trial = 0; trial < TRIALS; trial++) {
        const TrialStage expected = trial < next    ? TRIAL_STAGE_FINISHED
                                    : trial == next ? TRIAL_STAGE_PENDING
                                                    : TRIAL_STAGE_SHUT;
        Test_Check(catalog.stage[trial] == expected,
                   "a stage is finished, open or shut by progress");
    }
}

static void check_ladder(void) {
    Fixture_Boot(0);
    Fixture_Seat(0, 0);
    const Profile *profile = &g_localPlayerProfiles[0];
    g_gameSettings.controllerMode = MODE_ONE_PLAYER;

    for (int trial = 0; trial < TRIALS; trial++) {
        g_selectedLevelId = trial;
        g_gameSettings.counters.humanWon = 0;
        check_map(trial);
        for (int later = trial + 1; later < TRIALS; later++) {
            Test_Check(press_trial(later) == MOTECH_ERR_INVALID, "a shut trial starts nothing");
        }
        Fixture_ClearScreens();
        Test_Check(press_trial(trial) == MOTECH_OK && Fixture_TopScreen() < 0, "a first tap starts nothing");
        Test_Check(press_trial(trial) == MOTECH_OK &&
                       Fixture_TopScreen() == PAUSE_SCREEN_START && g_selectedLevelId == trial,
                   "the open trial starts its own level");

        const Profile before = *profile;
        Test_Check(Fixture_PlayTrial(MODE_ONE_PLAYER, trial, false) == MOTECH_OK &&
                       Fixture_SameBytes(&before, profile, sizeof before),
                   "a lost trial changes nothing");
        Test_Check(Fixture_PlayTrial(MODE_ONE_PLAYER, trial, true) == MOTECH_OK, "a won trial");
        Test_Check(Defs_TestBit((void *)profile->slotLevels[0], trial) == 1,
                   "the reward of the trial is taken once");

        if (trial + 1 < TRIALS) {
            Test_Check(Fixture_CountBits(profile->levelFlags[0], TRIALS) == trial + 1,
                       "the finished trials are counted");
            const Profile taken = *profile;
            (void)Fixture_PlayTrial(MODE_ONE_PLAYER, trial, true);
            Test_Check(Fixture_SameBytes(&taken, profile, sizeof taken),
                       "a replay rewards nothing");
            TrialsCatalog catalog;
            Fixture_ClearScreens();
            Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.focus == trial + 1,
                       "the cursor moves to the trial a win opens");
        }
    }

    Test_Check(Fixture_CountBits(profile->levelFlags[0], TRIALS) == 0, "the last trial restarts");
    Test_Check(Defs_TestBit((void *)profile->kindFlags, 0) == 1, "the character is finished");
    for (int badge = 45; badge <= 48; badge++) {
        Test_Check(Defs_TestBit((void *)profile->achievementFlags, badge) == 1, "a boss badge");
    }
    Test_Check(Achieve_CountEarnedAchievements(0) == 4, "the ladder earns the four boss badges");
    Test_Check(Defs_TestBit((void *)&profile->achievementFlags[7], 17) == 1, "the character flag");

    /* What the 36 reward codes of the ladder leave. */
    Test_Check(profile->levelProgress[0] == 5, "codes 1 and 2 count three steps of progress");
    Test_Check(profile->progress == 1280 && profile->count == 1, "codes 57 and 53");
    Test_Check(profile->bonus2 == 10 && profile->bonus1 == 50 && profile->bonus0 == 50,
               "codes 16, 23 and 24");
    Test_Check(profile->unlockFlags[0] == 0xFF && profile->unlockFlags[1] == 0xFF,
               "the weapon rewards open the first sixteen weapons");
    Test_Check(profile->unlockFlags[2] == 0xFF && profile->unlockFlags[3] == 0x6F,
               "the achievement rewards mark their weapons");
    Test_Check(profile->statisticsTail == 0x3, "the rewards past fifteen mark the tail byte");

    Fixture_ClearScreens();
    g_gameSettings.counters.humanWon = 1;
    g_selectedLevelId = TRIALS - 1;
    Achieve_SelectPostResultScreen();
    Test_Check(Fixture_TopScreen() == TRIALS_NEXT_CHARACTER,
               "the last trial leads to the fighters");
    Fixture_ClearScreens();
    g_selectedLevelId = 10;
    g_gameSettings.counters.humanWon = 1;
    Achieve_SelectPostResultScreen();
    Test_Check(Fixture_TopScreen() == TRIALS_OWNER_CATALOG, "any other trial leads to the map");
}

static void check_other_modes(void) {
    Fixture_Boot(0);
    Fixture_Seat(0, 1);
    Fixture_Seat(1, 2);
    Fixture_Seat(2, 3);
    g_gameSettings.playerSettings[2].locked = 1;
    static const int bosses[] = {4, 9, 22, 35};
    for (size_t i = 0; i < sizeof bosses / sizeof bosses[0]; i++) {
        Test_Check(Fixture_PlayTrial(MODE_TWO_PLAYER, bosses[i], true) == MOTECH_OK, "a boss");
        Test_Check(Defs_TestBit(&g_localPlayerProfiles[0].achievementFlags, 49) == (i == 3),
                   "the last boss badge waits for all four");
    }
    for (int seat = 0; seat < PROFILES; seat++) {
        const Profile *profile = &g_localPlayerProfiles[seat];
        const bool human = seat < 2;
        Test_Check(Fixture_CountBits(profile->levelFlags[1], TRIALS) == (human ? 4 : 0),
                   "both humans finish the two player trials");
        Test_Check(profile->trackFlags == (human ? 0xF : 0), "both humans beat every track");
    }

    Fixture_Boot(0);
    Fixture_Seat(0, 1);
    Test_Check(Fixture_PlayTrial(MODE_CAMPAIGN, 7, true) == MOTECH_OK &&
                   Defs_TestBit(g_localPlayerProfiles[0].levelFlags[3], 7) == 1,
               "a campaign trial is finished in its own bank");
    Test_Check(Fixture_PlayTrial(MODE_MATCH, 8, true) == MOTECH_OK &&
                   Fixture_CountBits((const u8 *)g_localPlayerProfiles[0].levelFlags, 8 * 5 * 4) ==
                       1,
               "a match records no trial");

    /* A timed trial keeps the shortest time. The preset allows 200 seconds and the clock keeps the
     * rest. */
    static const struct {
        int left_seconds, best;
    } runs[] = {{150, 50}, {100, 50}, {180, 20}, {50, 20}};
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; i++) {
        g_gameSettings.counters.timeLimit = (f32)(runs[i].left_seconds * 15) + 0.5f;
        Test_Check(Fixture_PlayTrial(MODE_TIMED, 3, true) == MOTECH_OK &&
                       g_localPlayerProfiles[0].times[3] == runs[i].best,
                   "the best time is the shortest one");
    }
    Test_Check(Fixture_PlayTrial(MODE_TIMED, TRIALS - 1, true) == MOTECH_OK,
               "the last timed trial");
    g_selectedLevelId = TRIALS;
    g_gameSettings.counters.humanWon = 1;
    g_gameSettings.controllerMode = MODE_TIMED;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_ERR_NOT_FOUND, "a level past the trials");
}

static void check_cups(void) {
    static const int entries[CUPS] = {5, 7, 17, 11};
    int stages_total = 0;

    for (int cup = 0; cup < CUPS; cup++) {
        Fixture_Boot(0);
        Com_RngReseed(UINT64_C(0x1234) + (uint64_t)cup);
        Test_Check(ScenarioSetup_GetCategoryEntryCount(cup) == entries[cup], "the cup length");
        bool seen[TRIALS] = {false};
        /* The arenas the list entries of the cup name, which its Gauntlet must cover. */
        bool named[TRIALS] = {false};
        for (int entry = 1; entry < entries[cup]; entry++) {
            const s32 arena = ScenarioSetup_ResolveArenaFromSelection(cup, entry);
            Test_Check(arena >= 0 && arena < TRIALS && !named[arena],
                       "every entry of a cup names its own arena");
            named[arena] = true;
        }
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(cup, 0) ==
                       ScenarioSetup_ResolveArenaFromSelection(cup, 1),
                   "the cup entry shows its first arena");
        stages_total += entries[cup] - 1;
        Rotation_Start(ROTATION_GAUNTLET, cup);

        /* The first arena opens with the setup, the rest each follow a finished match. */
        const int arenas = Arenas_Count(cup);
        Test_Check(Rotation_Next(), "the first arena");
        for (int stage = 1; stage <= arenas; stage++) {
            Test_Check(g_selectedLevelId >= 0 && g_selectedLevelId < TRIALS && !seen[g_selectedLevelId], "a Gauntlet never repeats an arena");
            seen[g_selectedLevelId] = true;
            Fixture_ClearScreens();
            Frontend_ContinueCupOrOpenResults();
            if (stage < arenas) {
                Test_Check(Fixture_MatchStarts() == 1, "the next arena starts");
            } else {
                Test_Check(Fixture_MatchStarts() == 0 && Fixture_TopScreen() >= 0, "the finished Gauntlet leaves for the setup");
            }
        }
        for (int arena = 0; arena < TRIALS; arena++) {
            Test_Check(!named[arena] || seen[arena], "it plays every arena the list of its type names");
        }
        Test_Check(!Rotation_Next(), "a finished Gauntlet draws no arena");
    }
    Test_Check(stages_total == 4 + 6 + 16 + 10, "the four lists hold thirty six arenas");
    Rotation_End();
    Test_Check(ScenarioSetup_ResolveArenaFromSelection(CUPS, 1) == 0 &&
                   ScenarioSetup_ResolveArenaFromSelection(0, 5) == 0,
               "an unknown cup or entry names no arena");
}

/** Moves the cursor to a stage and reads its goal. */
static const char *goal_of(int trial) {
    const MwuiAction focus = {.kind = MWUI_ACT_FOCUS, .id = TRIALS_ID_LEVEL_FIRST + trial};
    Test_Check(G_MenuTrialsAction(TRIALS_OWNER_CATALOG, &focus) == MOTECH_OK, "the cursor moves to an open stage");
    const char *goal = G_TrialsGoal();
    Test_Check(goal != nullptr, "every stage has a goal line");
    return goal;
}

/** One player meets only the stages of the tree of the character, so no open stage asks for a count of nothing. */
static void check_side_stages(void) {
    enum { LACKS = 1, HOLDS = 2 };
    Fixture_Boot(0);
    Fixture_Tree(LACKS, false);
    Fixture_Tree(HOLDS, true);
    Fixture_Seat(0, LACKS);
    g_gameSettings.controllerMode = MODE_ONE_PLAYER;
    Fixture_Option("g_unlockAllTrials", true);
    TrialsCatalog catalog;
    Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK, "the map is read");
    for (int trial = 0; trial < TRIALS; trial++) {
        const bool boss = trial == 4 || trial == 9 || trial == 22 || trial == 35; /* its goal names the boss */
        if (catalog.stage[trial] >= TRIAL_STAGE_PENDING && !boss) {
            const char *goal = goal_of(trial);
            Test_Check(strstr(goal, " 0 ") == nullptr, goal);
        }
    }
    for (int trial = 0; trial < TRIALS; trial++) {
        const bool side = trial == MYSTIC || trial == WICKED_DANCE;
        Test_Check(catalog.stage[trial] == (side ? TRIAL_STAGE_HIDDEN : TRIAL_STAGE_FINISHED),
                   "Unlock All Trials opens the tree of the character");
    }
    Test_Check(press_trial(MYSTIC) == MOTECH_ERR_INVALID && press_trial(WICKED_DANCE) == MOTECH_ERR_INVALID,
               "a stage outside the tree starts nothing");

    Fixture_Option("g_unlockAllTrials", false);
    Defs_SetBitValue(g_localPlayerProfiles[0].levelFlags[0], MYSTIC, 1);
    Defs_SetBitValue(g_localPlayerProfiles[0].levelFlags[0], WICKED_DANCE, 1);
    Fixture_ClearScreens();
    Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.stage[MYSTIC] == TRIAL_STAGE_HIDDEN &&
                   catalog.stage[WICKED_DANCE] == TRIAL_STAGE_HIDDEN,
               "a stage finished with another character stays outside the tree");

    g_gameSettings.playerSettings[0].character = HOLDS;
    Fixture_ClearScreens();
    Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK && catalog.stage[MYSTIC] == TRIAL_STAGE_FINISHED &&
                   catalog.stage[WICKED_DANCE] == TRIAL_STAGE_FINISHED,
               "a character whose tree holds the stages has them");
    Test_Check(strcmp(goal_of(MYSTIC), "TAG THE MONKEY 2 TIMES") == 0, "Mystic says its tags");
    Test_Check(strcmp(goal_of(WICKED_DANCE), "ACQUIRE 7 TEAM FRAGS") == 0, "Wicked Dance says its team frags");
}

void Test_Progression(void) {
    check_ladder();
    check_other_modes();
    check_cups();
    check_side_stages();
}
