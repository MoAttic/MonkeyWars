#ifndef FRONTEND_RESULTS_MARKLINKEDTRIALSAVAILABLE_H
#define FRONTEND_RESULTS_MARKLINKEDTRIALSAVAILABLE_H
/**
 * @module The links between the trials of g_trialCatalogue. The preset of a trial names up to four trials it leads to.
 */
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/STATERECAT91.H"

/**
 * Reads the preset a trial plays in the play mode in force: the one of the character for one player, else the one of the mode.
 * @param trial Trial number, 0 to TRIAL_CATALOGUE_COUNT minus one.
 * @return The preset, valid until the next read, or nullptr for a play mode with no trials or a pack without the preset.
 */
const Preset *Results_TrialPreset(s32 trial);

/**
 * Marks the trials a finished trial leads to as pending, except those the map already owns.
 * @param entryIndex Trial number of the finished trial.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a trial with no preset.
 */
int Results_MarkLinkedTrialsAvailable(s32 entryIndex);

/**
 * Puts the cursor of the map on the trial played last, or on the first one it leads to when a human just won it. The cursor
 * goes to the first trial when that one is not owned.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a trial with no preset.
 */
int Results_SelectSuggestedTrial(void);
#endif
