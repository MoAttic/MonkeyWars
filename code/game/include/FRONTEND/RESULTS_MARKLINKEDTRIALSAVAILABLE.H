#ifndef FRONTEND_RESULTS_MARKLINKEDTRIALSAVAILABLE_H
#define FRONTEND_RESULTS_MARKLINKEDTRIALSAVAILABLE_H
/**
 * @module The links between the trials of g_trialCatalogue. The preset of a trial names up to four trials it leads to.
 */
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/STATERECAT91.H"

/** The characters of the cartridge, and those a one player trial never offers. */
enum { TRIAL_ROSTER = 19, TRIAL_LOCKED_FIRST = 11, TRIAL_LOCKED_LAST = 14 };

/**
 * Tells whether the one player tree of a character holds a trial: the first trial, and every one a preset of the character
 * links to. The preset of a trial outside the tree names no goal.
 * @param trial Trial number.
 * @param character Roster id.
 * @return True when the map of the character shows the trial.
 */
bool Results_TreeHolds(s32 trial, s32 character);

/**
 * Reads the preset a one player trial plays. A trial outside the tree of the character, which Unlock All Trials and the wins of
 * another character open, plays the preset of the first offered character whose tree holds it, with no link and no reward.
 * @param trial Trial number.
 * @param character Roster id.
 * @return The preset, valid until the next read, or nullptr for a pack without the preset.
 */
Preset *Results_OnePlayerPreset(s32 trial, s32 character);

/**
 * Reads the preset that the map reads a trial with in the play mode in force: the one of the character for one player, else the
 * one of the mode. Its links are the tree of the character, so a trial outside it has a blank one.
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
