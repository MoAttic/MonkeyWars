/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The way through the results: the rows of a match and of a trial, the one player results and what
 * follows them, the trial map after them and the sweep that opens the match results. */
#include "ACHIEVE/ACHIEVE_OPENRESULTSFRONTEND.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTS_GETWEAPONICONVALUE.H"
#include "FRONTEND/RESULTS_MARKLINKEDTRIALSAVAILABLE.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "results_fixture.h"
#include <math.h>

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);

enum {
    SETUP_SCREEN = 20,
    TRIALS_SCREEN = 15,
    CATALOG_SCREEN = 10,
    MAIN_SCREEN = 3,
    LAST_LEVEL = 35,
    NO_CUP = -1,
    TWO_PLAYER_TRIAL = 2
};

/** Sends one action to a results screen. */
static int act(int owner, MwuiActionKind kind, int id) {
    const MwuiAction action = {.kind = kind, .id = id};
    return G_MenuResultsAction(owner, &action);
}

/** Opens a finished match or trial on screen 17. */
static void on_results(int mode) {
    Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0xA5);
    g_gameSettings.controllerMode = (u8)mode;
    g_log.top = RESULTS_OWNER_RESULTS;
}

/** CONTINUE goes on, QUIT and back leave at once with no question, and what neither page holds
 * changes nothing. */
void Case_ResultActions(void) {
    for (int mode = 0; mode <= 4; mode++) {
        on_results(mode);
        Test_Check(act(RESULTS_OWNER_RESULTS, MWUI_ACT_ACTIVATE, RESULTS_ROW_CONTINUE) == MOTECH_OK,
                   "CONTINUE");
        Test_Check(g_log.releases == 1 && g_log.sweeps == 1 && g_log.cup == 99,
                   "the match ends once behind one sweep and the cup stays");
        Test_Check(mode == 0 ? g_log.continues == 1 && g_log.top == RESULTS_OWNER_RESULTS
                             : g_log.continues == 0 && g_log.top == TRIALS_SCREEN,
                   "a match goes to the next one and a trial to the trial page");

        static const MwuiActionKind leaving[] = {MWUI_ACT_ACTIVATE, MWUI_ACT_BACK};
        for (size_t i = 0; i < 2; i++) {
            on_results(mode);
            Test_Check(act(RESULTS_OWNER_RESULTS, leaving[i], RESULTS_ROW_QUIT) == MOTECH_OK,
                       "QUIT and back");
            Test_Check(g_log.releases == 1 && g_log.sweeps == 0 && g_log.continues == 0 &&
                           g_log.cup == NO_CUP,
                       "the match and the cup end at once");
            Test_Check(
                g_log.top == (mode == 0 ? SETUP_SCREEN : TRIALS_SCREEN) &&
                    g_log.exit_from == (mode == 0 ? SETUP_SCREEN : 0),
                "a match leaves for the exit screen of its setup and a trial for the trial page");
        }
    }

    on_results(0);
    static const MwuiActionKind quiet[] = {MWUI_ACT_NONE, MWUI_ACT_FOCUS, MWUI_ACT_ADJUST};
    for (size_t i = 0; i < sizeof quiet / sizeof quiet[0]; i++) {
        Test_Check(act(RESULTS_OWNER_RESULTS, quiet[i], RESULTS_ROW_QUIT) == MOTECH_OK,
                   "moving does nothing");
        Test_Check(act(RESULTS_OWNER_PREVIEW, quiet[i], RESULTS_ROW_QUIT) == MOTECH_OK,
                   "moving does nothing");
    }
    Test_Check(act(RESULTS_OWNER_RESULTS, MWUI_ACT_LEVEL, 0) == MOTECH_ERR_INVALID,
               "no slider on the page");
    Test_Check(act(RESULTS_OWNER_RESULTS, MWUI_ACT_ACTIVATE, 0) == MOTECH_ERR_NOT_FOUND &&
                   act(RESULTS_OWNER_PREVIEW, MWUI_ACT_ACTIVATE, 0) == MOTECH_ERR_NOT_FOUND,
               "neither page has a row it does not hold");
    Test_Check(act(0, MWUI_ACT_BACK, 0) == MOTECH_ERR_NOT_FOUND, "no other screen");
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_RESULTS, nullptr) == MOTECH_ERR_INVALID,
               "no action");
    Test_Check(g_log.releases == 0 && g_log.cues == 0 && g_log.continues == 0 && g_log.opened == 0,
               "none of them did a thing");
}

/** Builds screen 18 and answers how many save lines it has. */
static int preview_save_lines(void) {
    const UI_ScreenDef *def = Fixture_Screen(RESULTS_OWNER_PREVIEW);
    int focus = 0;
    const MwuiNode *root = def->build(def->state, &focus);
    Test_Check(root != nullptr && focus != 0,
               "screen 18 starts on an action");
    int lines = 0;
    for (int i = 0; i < root->child_count; i++) {
        lines += root->children[i].text_key != nullptr && strcmp(root->children[i].text_key, "results.save") == 0;
    }
    return lines;
}

/** Screen 18 says how the save of a won trial went, and what follows it depends on the ladder. */
void Case_TrialPresentation(void) {
    for (int won = 0; won < 2; won++) {
        Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0x5A);
        g_gameSettings.controllerMode = TWO_PLAYER_TRIAL;
        g_gameSettings.counters.humanWon = won;
        Fixture_Human(0, "ANA", 9);
        Fixture_Human(1, "BEN", 1);
        g_localPlayerProfiles[0].player = 0;
        Achieve_OpenResultsFrontend();
        Test_Check(g_log.top == RESULTS_OWNER_WIPE, "the finished match is swept first");
        for (int tick = 0; tick <= SWEEP_STEPS(MENU_SWEEP_MATCH); tick++) {
            G_ResultsFrameTick(SWEEP_FRAME);
        }
        Test_Check(g_log.top == RESULTS_OWNER_PREVIEW && g_log.saves == won,
                   "only a won trial writes the card");
        Test_Check(preview_save_lines() == won, "the save line shows after a save alone");
    }

    static const struct {
        int won, level, mode, next, picks;
    } after[] = {
        {0, LAST_LEVEL, 1, CATALOG_SCREEN, 0},
        {1, LAST_LEVEL - 1, 1, CATALOG_SCREEN, 0},
        {1, LAST_LEVEL, 1, NO_SCREEN, 1},
        {1, LAST_LEVEL, 2, MAIN_SCREEN, 0},
    };
    static const int rows[] = {RESULTS_ROW_CONTINUE, 0};
    for (size_t i = 0; i < sizeof after / sizeof after[0]; i++) {
        for (size_t r = 0; r < 2; r++) {
            Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0xA5);
            g_gameSettings.controllerMode = (u8)after[i].mode;
            g_gameSettings.counters.humanWon = after[i].won;
            g_gameSettings.counters.m_bCTFOn = 1;
            g_gameSettings.counters.m_bFragTagOn = 1;
            g_selectedLevelId = after[i].level;
            g_log.top = RESULTS_OWNER_PREVIEW;
            const MwuiActionKind kind = rows[r] ? MWUI_ACT_ACTIVATE : MWUI_ACT_BACK;
            Test_Check(act(RESULTS_OWNER_PREVIEW, kind, rows[r]) == MOTECH_OK,
                       "each way leaves screen 18");
            Test_Check(g_log.releases == 1 && g_log.top == after[i].next &&
                           g_log.character_pick == after[i].picks,
                       "the ladder and the mode pick what follows");
            Test_Check(!g_gameSettings.counters.m_bCTFOn && !g_gameSettings.counters.m_bFragTagOn,
                       "no rule carries over");
        }
    }
}

/** The links of a finished trial open its followers and put the cursor on the first of them. */
void Case_TrialMap(void) {
    static Preset preset;
    Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0);
    static const struct {
        int mode, row;
    } modes[] = {{1, 0}, {2, 1}, {3, 3}, {4, 2}};
    for (size_t i = 0; i < 4; i++) {
        g_gameSettings.controllerMode = (u8)modes[i].mode;
        g_trialCatalogue.player = 0;
        g_gameSettings.playerSettings[0].character = 5;
        g_preset = &preset;
        Test_Check(Results_TrialPreset(0) == &preset && g_preset_row == modes[i].row &&
                       g_preset_column == (modes[i].mode == 1 ? 5 : 0),
                   "each play mode reads its own preset");
    }
    g_gameSettings.controllerMode = 0;
    Test_Check(Results_TrialPreset(0) == nullptr, "a match has no trial preset");

    g_gameSettings.controllerMode = 2;
    g_preset = nullptr;
    Test_Check(Results_MarkLinkedTrialsAvailable(0) == MOTECH_ERR_NOT_FOUND,
               "a pack without the preset");
    g_preset = &preset;
    memset(&g_trialCatalogue, 0, sizeof g_trialCatalogue);
    preset = (Preset){.header = {0, 0xFF, 3, TRIAL_CATALOGUE_COUNT}};
    Defs_SetBitValue(g_trialCatalogue.owned, TRIAL_CATALOGUE_COUNT - 1, 1);
    Test_Check(Results_MarkLinkedTrialsAvailable(0) == MOTECH_OK, "the links are read");
    for (int trial = 0; trial < TRIAL_CATALOGUE_COUNT; trial++) {
        Test_Check(Defs_TestBit(g_trialCatalogue.pending, trial) == (trial == 2),
                   "0 and 0xFF name no trial and an owned one is not pending");
    }

    Defs_SetBitValue(g_trialCatalogue.owned, 2, 1);
    Defs_SetBitValue(g_trialCatalogue.owned, 7, 1);
    g_selectedLevelId = 7;
    g_gameSettings.counters.humanWon = 0;
    Test_Check(Results_SelectSuggestedTrial() == MOTECH_OK && g_trialCatalogue.selection == 7,
               "a lost trial stays picked");
    g_gameSettings.counters.humanWon = 1;
    Test_Check(Results_SelectSuggestedTrial() == MOTECH_OK && g_trialCatalogue.selection == 0,
               "the first link, 0xFF here, names no trial");
    preset = (Preset){.header = {0, 3, 8, 0}};
    Test_Check(Results_SelectSuggestedTrial() == MOTECH_OK && g_trialCatalogue.selection == 2,
               "a won trial leads on");
    g_preset = nullptr;
    Test_Check(Results_SelectSuggestedTrial() == MOTECH_ERR_NOT_FOUND &&
                   g_trialCatalogue.selection == 0,
               "no preset");
    static const s32 outside[] = {-1, TRIAL_CATALOGUE_COUNT, 5};
    for (size_t i = 0; i < 3; i++) {
        g_selectedLevelId = outside[i];
        g_trialCatalogue.selection = 9;
        Test_Check(Results_SelectSuggestedTrial() == MOTECH_OK && g_trialCatalogue.selection == 0,
                   "a trial outside the map or not owned puts the cursor on the first");
    }

    g_loadoutWeaponItems[7] = (EquipEntry){.item = 71, .kind = 9001};
    g_loadoutColumnOneItems[3] = (EquipEntry){.item = 31, .kind = 9002};
    g_loadoutColumnFourItems[2] = (EquipEntry){.item = 41, .kind = 9003};
    g_loadoutColumnOneItems[0].item = 11;
    Test_Check(Results_GetWeaponIconValue(9001) == 71 && Results_GetWeaponIconValue(9002) == 31 &&
                   Results_GetWeaponIconValue(9003) == 41 && Results_GetWeaponIconValue(9004) == 11,
               "a weapon icon comes from its table, else the first of the second");
}

/** The sweep lasts 26 built frames, takes the focus while it runs and ends early when its page
 * refuses a refresh. */
void Case_Sweep(void) {
    const UI_ScreenDef *def = Fixture_Screen(RESULTS_OWNER_RESULTS);
    const UI_ScreenDef *wipe = Fixture_Screen(RESULTS_OWNER_WIPE);
    Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0xA5);
    Fixture_Human(0, "ANA", 1);
    Frontend_InitMatchResultsMenu();
    Test_Check(g_log.top == RESULTS_OWNER_WIPE && g_log.opened == 0 && ResultsSweep_Active(),
               "the sweep comes before the results");
    for (int tick = 1; tick <= SWEEP_STEPS(MENU_SWEEP_MATCH); tick++) {
        int focus = 0;
        const MwuiNode *cover = wipe->build(wipe->state, &focus);
        Test_Check(cover != nullptr && cover->child_count == 1 && focus == 0,
                   "no row can be picked under the sweep");
        G_ResultsFrameTick(SWEEP_FRAME);
        Test_Check(ResultsSweep_Active() == (tick < SWEEP_STEPS(MENU_SWEEP_MATCH)) &&
                       g_log.refreshes == (tick < SWEEP_STEPS(MENU_SWEEP_MATCH) ? tick : tick - 1) &&
                       g_log.opened == (tick == SWEEP_STEPS(MENU_SWEEP_MATCH)),
                   "one frame a tick");
    }
    G_ResultsFrameTick(SWEEP_FRAME);
    Test_Check(g_log.refreshes == SWEEP_STEPS(MENU_SWEEP_MATCH) - 1 && g_log.opened == 1 &&
                   g_log.top == RESULTS_OWNER_RESULTS,
               "a finished sweep refreshes nothing");
    int focus = 0;
    Test_Check(def->build(def->state, &focus) != nullptr && focus == RESULTS_ROW_CONTINUE,
               "then the page takes the focus");

    /* A bot of no known difficulty leaves the page nothing to show. */
    Fixture_Bot(7, "BAD", 1)->team = 3;
    Test_Check(def->build(def->state, &focus) == nullptr, "a refused snapshot builds no page");
}
