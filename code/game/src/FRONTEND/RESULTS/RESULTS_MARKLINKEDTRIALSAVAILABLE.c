/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Opens the trials a finished trial leads to.
 */
#include "FRONTEND/RESULTS_MARKLINKEDTRIALSAVAILABLE.H"

#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "TYPES.H"
#include "motech/status.h"

#include <string.h>

extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);

bool Results_TreeHolds(s32 trial, s32 character) {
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

Preset *Results_OnePlayerPreset(s32 trial, s32 character) {
    if (!Results_TreeHolds(trial, character)) {
        for (s32 lender = 0; lender < TRIAL_ROSTER; lender++) {
            const bool locked = lender >= TRIAL_LOCKED_FIRST && lender <= TRIAL_LOCKED_LAST;
            if (locked || !Results_TreeHolds(trial, lender)) {
                continue;
            }
            Preset *lent = Achieve_CopyPreset(trial, 0, lender); /* a copy of the pack, free to change */
            if (lent != nullptr) {
                memset(lent->header, 0, sizeof lent->header);
                lent->recorded = 0;
            }
            return lent;
        }
    }
    return Achieve_CopyPreset(trial, 0, character);
}

const Preset *Results_TrialPreset(s32 trial) {
    switch (g_gameSettings.controllerMode) {
    case 1:
        return Achieve_CopyPreset(trial, 0, g_gameSettings.playerSettings[g_trialCatalogue.player].character);
    case 2:
        return Achieve_CopyPreset(trial, 1, 0);
    case 3:
        return Achieve_CopyPreset(trial, 3, 0);
    case 4:
        return Achieve_CopyPreset(trial, 2, 0);
    default:
        return nullptr;
    }
}

/**
 * Marks the trials a finished trial leads to as pending, except those the map already owns.
 * @param entryIndex Trial number of the finished trial.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a trial with no preset.
 */
int Results_MarkLinkedTrialsAvailable(s32 entryIndex) {
    const Preset *preset = Results_TrialPreset(entryIndex);

    if (preset == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    for (size_t i = 0; i < sizeof preset->header; i++) {
        /* A link is a trial number plus one. 0 is no link, and the presets also hold 0xFF, which names no trial. */
        const s32 linked = preset->header[i] - 1;
        if (linked >= 0 && linked < TRIAL_CATALOGUE_COUNT && !Defs_TestBit(g_trialCatalogue.owned, linked)) {
            Defs_SetBitValue(g_trialCatalogue.pending, linked, 1);
        }
    }
    return MOTECH_OK;
}
