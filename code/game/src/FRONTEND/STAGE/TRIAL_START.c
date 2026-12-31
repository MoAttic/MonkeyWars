/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Starts a one player trial without the menus: the launch of the trial and boss commands and of their cvars.
 */
#include <stdio.h>

#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/BOSS_STATE.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATEPAIR.H"
#include "COMMON/STATERECAT91.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/RUNNER_MATCH.H"
#include "TYPES.H"

extern struct ResultsOptionEntry g_trialCatalogueStages[];
extern void Random_SetSelectedStage(s32 kind, s32 level);

/** Play mode of a one player trial. */
static constexpr u8 TRIAL_PLAY_MODE = 1;
/** Roster size, and the characters a one player trial never offers. */
enum { TRIAL_ROSTER = 19, TRIAL_LOCKED_FIRST = 11, TRIAL_LOCKED_LAST = 14 };

/**
 * Tests whether the one player preset of a level seats an opponent kind for a character.
 * @param level Arena id.
 * @param character Roster id.
 * @param kind Opponent kind.
 * @return True when one of the preset's opponents is of the kind.
 */
static bool preset_seats(s32 level, s32 character, int kind) {
    const Preset *preset = Achieve_CopyPreset(level, 0, character);
    if (preset == nullptr) {
        return false;
    }
    for (size_t i = 0; i < sizeof preset->opponents / sizeof preset->opponents[0]; i++) {
        if (preset->opponents[i][0] == kind) {
            return true;
        }
    }
    return false;
}

/**
 * Tests whether the trial tree of a character holds a trial, as the trial map draws it: the first trial, and every one a
 * preset of the character links to. The preset of a trial outside the tree names no goal.
 * @param trial Trial number.
 * @param character Roster id.
 * @return True when the map of the character shows the trial.
 */
static bool tree_holds(s32 trial, s32 character) {
    if (trial == 0) {
        return true;
    }
    for (s32 from = 0; from < TRIAL_CATALOGUE_COUNT; from++) {
        const Preset *preset = Achieve_CopyPreset(from, 0, character);
        for (size_t link = 0; preset != nullptr && link < sizeof preset->header; link++) {
            if (preset->header[link] - 1 == trial) {
                return true;
            }
        }
    }
    return false;
}

/* A launch without a boss takes any character, and one for a boss takes a character the preset seats it for. */
static bool meets_boss(s32 level, s32 character, bool boss, int kind) {
    if (!boss) {
        return true;
    }
    return kind != 0 && preset_seats(level, character, kind);
}

/**
 * Picks the character of a launch.
 * @param level Arena id, which is also the trial number.
 * @param asked Roster id, or -1 for the first one that will do.
 * @param boss True when the preset must seat the boss of the level.
 * @return The roster id, or -1 when no character, or the asked one, has the trial and, for a boss, meets it.
 */
static s32 launch_character(s32 level, s32 asked, bool boss) {
    const int kind = Boss_KindOfLevel(level);
    for (s32 character = asked < 0 ? 0 : asked; character < TRIAL_ROSTER; character++) {
        const bool locked = character >= TRIAL_LOCKED_FIRST && character <= TRIAL_LOCKED_LAST;
        if (!locked && tree_holds(level, character) && meets_boss(level, character, boss, kind)) {
            return character;
        }
        if (asked >= 0) {
            break;
        }
    }
    return -1;
}

/**
 * Seats one new player in the first seat, as Character Select leaves a trial that is played without saving.
 * @param character Roster id.
 */
static void seat_player(s32 character) {
    for (size_t i = 0; i < sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]; i++) {
        g_gameSettings.playerSettings[i].enabled = 0;
        g_gameSettings.playerSettings[i].locked = 0;
        g_gameSettings.playerSettings[i].watched = 0;
    }
    /* A new profile belongs to no card, so a launch never writes one. */
    Player_InitializeProfileSlot(0);
    Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[0];
    seat->enabled = 1;
    seat->slot = 0;
    Fighter_Seat(seat, (int)character); /* it takes the look of a pack character away too */
    seat->variant = 0;
    ((unsigned char *)(ProfileStorage() + 0xf))[0] = (unsigned char)character;
}

/**
 * Seats a new player and starts a one player trial.
 *
 * @param trial Trial number.
 * @param character Roster id, or -1 to pick one.
 * @param boss Nonzero when the character's preset must seat the boss.
 * @return 1 when the trial started, 0 after saying why not.
 */
int Frontend_StartTrial(int trial, int character, int boss) {
    if (trial < 0 || trial >= TRIAL_CATALOGUE_COUNT) {
        (void)fprintf(stderr, "trial: no trial %d\n", trial);
        return 0;
    }
    const s32 level = g_trialCatalogueStages[trial].second;
    const s32 picked = launch_character(level, character, boss != 0);
    if (picked < 0) {
        if (character < 0) {
            (void)fprintf(stderr, "trial: no character has trial %d\n", trial);
        } else {
            (void)fprintf(stderr, "trial: character %d has no %s %d\n", character, boss ? "boss in trial" : "trial", trial);
        }
        return 0;
    }
    G_MatchReseed();
    g_gameSettings.controllerMode = TRIAL_PLAY_MODE;
    seat_player(picked);
    g_trialCatalogue = (TrialCatalogue){.player = 0, .selection = trial};
    Random_SetSelectedStage(g_trialCatalogueStages[trial].first, level);
    Stage_StartConfiguredMatch();
    Control_SetControllerMode(1);
    return 1;
}
