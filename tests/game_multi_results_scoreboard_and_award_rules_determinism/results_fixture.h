/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match a case sets up over the real game state, and what the stand ins of the fixture saw. */
#ifndef RESULTS_FIXTURE_H
#define RESULTS_FIXTURE_H

#include <string.h>

#include "COMMON/EFFECTRENDER.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "game/src/FRONTEND/RESULTS/RESULTS_ACTION.h"
#include "test_check.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

enum { SLOTS = 8, HUMANS = 4, NO_TEAM = 0xFF, BOT_TEAM = 4, ARENA = 6, SHOTS = 80, NO_SCREEN = -1 };

/** What the stand ins saw since the last Fixture_Match. */
typedef struct FixtureLog {
    int top;            /* the menu screen on top */
    int opened;         /* screens opened */
    int releases;       /* matches released */
    int sweeps;         /* sweeps out of the match results */
    int continues;      /* next matches asked for */
    int rematches;      /* matches played again */
    int cup;            /* 99 while a rotation runs, -1 once it ended */
    int exit_from;      /* the screen the match exit resolved from */
    int character_pick; /* character selects opened */
    int refreshes;      /* refreshes of the sweep */
    int saves;          /* cards written */
    int cues;           /* menu cues played */
    int quick;          /* what Menu_IsQuickmatchMatch answers */
    s32 reason;         /* what Frontend_GetMatchEndReason answers */
} FixtureLog;

extern FixtureLog g_log;

/** The preset every trial read gives, nullptr for a pack without one, and the row and column the
 * last read named. */
extern Preset *g_preset;
extern s32 g_preset_row, g_preset_column;

/**
 * Fills the match state with a byte, then sets what a finished match of a goal must hold: no
 * player, ten minutes, a limit of twenty frags, run out on the clock, and new profiles.
 * @param goal The goal.
 * @param poison The byte that every field the case does not set keeps.
 */
void Fixture_Match(ResultsGoal goal, int poison);

/**
 * Seats a human, whose profile holds the name.
 * @param slot Settings slot 0 to 3.
 * @param name Up to eight letters.
 * @param frags The frags.
 * @return The record.
 */
Shared_PlayerSettingsRecord *Fixture_Human(int slot, const char *name, int frags);

/**
 * Seats a bot of medium difficulty.
 * @param slot Settings slot.
 * @param name The name, upper case.
 * @param frags The frags.
 * @return The record.
 */
Shared_PlayerSettingsRecord *Fixture_Bot(int slot, const char *name, int frags);

/**
 * Requires the names of the results table, best first.
 * @param names The names, ended by nullptr.
 */
void Fixture_Order(const char *const *names);

/**
 * The definition UI_ScreensResults registered for a screen.
 * @param owner 17 or 18.
 * @return The definition.
 */
const UI_ScreenDef *Fixture_Screen(int owner);

void Case_SoloOrder(void);
void Case_ObjectiveOrder(void);
void Case_TeamOrder(void);
void Case_MedalBoundaries(void);
void Case_MedalRefusals(void);
void Case_WinRecord(void);
void Case_ResultActions(void);
void Case_TrialPresentation(void);
void Case_TrialMap(void);
void Case_MatchSaves(void);
void Case_Sweep(void);
void Case_PoisonedMatrix(void);
void Case_RoundIsolation(void);

#endif
