/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who plays: the screen Quickmatch, Create Match and the Trials share before each human loads a profile on Player Select. The
 * humans and the bots each have a row, and both turn from the first frame to the last. Left and right or a press turn the row under the
 * cursor, and neither leads on. Under them stands CONTINUE, or ENTER MATCH for Quickmatch, which has no page after this one, and then
 * GO BACK. The game leads through it in code/game/src/FRONTEND/PLAYERCOUNT/PLAYERFLOW.c.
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
    int start_bots;           /* the bots the screen opens on, or as many as the match needs if that is more */
} HeadcountLimits;

/** What the screen shows: the limits of the mode and the count chosen so far, which is always inside them. */
typedef struct HeadcountChoice {
    HeadcountLimits limits;
    Headcount count;
    bool enters; /* the match is entered from this screen, with ENTER MATCH in the place of CONTINUE */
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
 * Starts the screen over: one human beside the bots the mode starts on.
 * @param choice The choice, its limits set.
 */
void Headcount_Start(HeadcountChoice *choice);

/**
 * Gives the row that leads on from the screen.
 * @param choice The choice.
 * @return HEADCOUNT_ID_ENTER for a screen that enters its match, HEADCOUNT_ID_CONTINUE for any other.
 */
int Headcount_WayOn(const HeadcountChoice *choice);

/**
 * Applies a turn of the humans or of the bots, which takes one warrior away or adds one. A press on a row adds one. The bots make room
 * for a human more and fill in for one less, as far as the limits ask, and a turn of the bots leaves the humans alone.
 * @param choice The choice, its count inside the limits. A turn that finds no room leaves it alone.
 * @param action The solved action.
 * @return True for a turn of either row, whether it found room or not.
 */
bool Headcount_Act(HeadcountChoice *choice, const MwuiAction *action);

#ifdef __cplusplus
}
#endif

#endif
