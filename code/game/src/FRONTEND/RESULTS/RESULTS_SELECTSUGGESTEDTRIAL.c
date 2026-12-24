/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Picks the trial the cursor of the trial map starts on.
 */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTS_MARKLINKEDTRIALSAVAILABLE.H"
#include "TYPES.H"
#include "motech/status.h"

extern s32 Defs_TestBit(void *bitArray, s32 index);

/**
 * Puts the cursor of the map on the trial played last, or on the first one it leads to when a human just won it. The cursor
 * goes to the first trial when that one is not owned.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a trial with no preset.
 */
int Results_SelectSuggestedTrial(void) {
    TrialCatalogue *map = &g_trialCatalogue;
    s32 trial = g_selectedLevelId;

    map->selection = 0;
    if (trial < 0 || trial >= TRIAL_CATALOGUE_COUNT || !Defs_TestBit(map->owned, trial)) {
        return MOTECH_OK;
    }
    if (g_gameSettings.counters.humanWon != 0) {
        const Preset *preset = Results_TrialPreset(trial);
        if (preset == nullptr) {
            return MOTECH_ERR_NOT_FOUND;
        }
        trial = 0;
        for (size_t i = 0; i < sizeof preset->header; i++) {
            if (preset->header[i] > 0) {
                trial = preset->header[i] - 1;
                break;
            }
        }
        if (trial >= TRIAL_CATALOGUE_COUNT || !Defs_TestBit(map->owned, trial)) {
            return MOTECH_OK;
        }
    }
    map->selection = trial;
    return MOTECH_OK;
}
