/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who plays: the screen Quickmatch, Create Match and the Trials share before each human loads a profile on Player Select. It
 * asks for the humans first. Once they are accepted, the bots appear under them on the same screen, up to the limit of the mode.
 * Create Match and the Trials lead on from either row with CONTINUE. Quickmatch has no page after this one: each row is confirmed
 * alone over GO BACK, and ENTER MATCH shows once both are. The game leads through it in
 * code/game/src/FRONTEND/PLAYERCOUNT/PLAYERFLOW.c.
 */
#ifndef UI_SCREENS_HEADCOUNT_H
#define UI_SCREENS_HEADCOUNT_H

#include <stdbool.h>

#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The owner of the screen, as screens.h numbers it. */
enum { HEADCOUNT_SCREEN = 26 };

/** The option that holds the most warriors of a match, and what it starts at. */
#define HEADCOUNT_MOST_CVAR "g_maxWarriors"
enum { HEADCOUNT_MOST_DEFAULT = 4 };

/** The humans and the bots of a match. All zeros is a count nobody chose yet. */
typedef struct Headcount {
    int humans, bots;
} Headcount;

/** What a mode allows. */
typedef struct HeadcountLimits {
    int min_humans, max_humans;
    int max_bots;
    int min_total, max_total; /* of humans and bots together */
    int start_bots;           /* the bots the row opens on, or as many as the match needs if that is more */
} HeadcountLimits;

/** What left and right turn: the humans, or the bots once the humans are accepted. Nothing turns once the whole count of a screen that
 * enters its match is ready. */
typedef enum HeadcountStep { HEADCOUNT_STEP_HUMANS = 0, HEADCOUNT_STEP_BOTS, HEADCOUNT_STEP_READY } HeadcountStep;

/** What the screen shows: the limits of the mode, the count chosen so far and the step. The humans are always inside the limits, and
 * past their step the whole count is. */
typedef struct HeadcountChoice {
    HeadcountLimits limits;
    Headcount count;
    HeadcountStep step;
    bool enters; /* the match is entered from this screen, with ENTER MATCH on the ready step and no CONTINUE before it */
} HeadcountChoice;

/** Row ids. */
enum { HEADCOUNT_ID_BACK = 1, HEADCOUNT_ID_HUMANS = 40, HEADCOUNT_ID_BOTS = 41, HEADCOUNT_ID_CONTINUE = 42, HEADCOUNT_ID_ENTER = 43 };

/**
 * The limits of Quickmatch and Create Match: two warriors at least, no more humans than pads, and a match of bots alone is one.
 * @param most The most warriors, 2 or more.
 * @return The limits.
 */
HeadcountLimits Headcount_MatchLimits(int most);

/**
 * The limits of a Trial, which has a human to keep its record.
 * @param seats The most fighters of the Trial, 1 or 2.
 * @return The limits.
 */
HeadcountLimits Headcount_TrialLimits(int seats);

/**
 * Gives what the screen shows. The game writes it before it opens the screen.
 * @return Process wide state, never null.
 */
HeadcountChoice *Headcount_Choice(void);

/**
 * Tells whether a count is inside its limits.
 * @param limits The limits.
 * @param count The count.
 * @return True when it is.
 */
bool Headcount_Fits(const HeadcountLimits *limits, Headcount count);

/**
 * Brings a count inside limits that may have changed since it was chosen.
 * @param limits The limits.
 * @param count The count.
 * @return The nearest count inside them.
 */
Headcount Headcount_Keep(const HeadcountLimits *limits, Headcount count);

/**
 * Starts the screen over: one human and no bot yet.
 * @param choice The choice, its limits set.
 */
void Headcount_Start(HeadcountChoice *choice);

/**
 * Accepts the humans. The bots start at the start value of the mode, or at as many as the match needs.
 * @param choice The choice, on the step of the humans. Its step is that of the bots after this unless there is no place for one.
 * @return True when there is a bot to choose, false when the count stands as it is.
 */
bool Headcount_AcceptHumans(HeadcountChoice *choice);

/**
 * Goes back to the humans. The bots go, because another number of humans changes how many fit.
 * @param choice The choice.
 */
void Headcount_FoldBots(HeadcountChoice *choice);

/**
 * Goes back to the row that was chosen last and keeps the count: the bots, or the humans when they leave no place for one.
 * @param choice The choice, its count inside the limits.
 */
void Headcount_Reopen(HeadcountChoice *choice);

/**
 * Tells whether the row of the bots is on show: on its own step, and on the ready step when there was a place for one.
 * @param choice The choice.
 * @return True when it is.
 */
bool Headcount_ShowsBots(const HeadcountChoice *choice);

/**
 * Gives the row in force, which the cursor starts on and a press confirms.
 * @param choice The choice.
 * @return HEADCOUNT_ID_HUMANS, HEADCOUNT_ID_BOTS or HEADCOUNT_ID_ENTER.
 */
int Headcount_Row(const HeadcountChoice *choice);

/**
 * Tells whether a turn of the row in force finds room.
 * @param choice The choice.
 * @param delta Below zero to take a warrior away, above zero to add one.
 * @return True when it does.
 */
bool Headcount_Turns(const HeadcountChoice *choice, int delta);

/**
 * Applies a turn of the row in force, which takes one warrior away or adds one.
 * @param choice The choice, left alone by a turn that finds no room.
 * @param action The solved action.
 * @return True for a turn of that row, whether it found room or not. The ready step has none.
 */
bool Headcount_Act(HeadcountChoice *choice, const MwuiAction *action);

#ifdef __cplusplus
}
#endif

#endif
