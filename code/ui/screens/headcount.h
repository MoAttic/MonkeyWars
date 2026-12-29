/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who plays: the first two of the three screens that Quickmatch, Create Match and the Trials share. Screen 1 asks how many
 * fighters play in all. Screen 2 shares that number out between HUMANS and BOTS, so a turn of one row turns the other the other way.
 * Screen 3, where each human loads a profile, is Player Select. The game leads from one to the next in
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

/** The owners of Screen 1 and Screen 2, as screens.h numbers them. */
enum { HEADCOUNT_SCREEN_TOTAL = 26, HEADCOUNT_SCREEN_SPLIT = 20051 };

/** The humans and the bots of a match. All zeros is a count nobody chose yet. */
typedef struct Headcount {
    int humans, bots;
} Headcount;

/** What a mode allows. */
typedef struct HeadcountLimits {
    int min_humans, max_humans;
    int max_bots;
    int min_total, max_total; /* of humans and bots together */
} HeadcountLimits;

/** The row a turn is for. */
typedef enum HeadcountRow { HEADCOUNT_HUMANS, HEADCOUNT_BOTS } HeadcountRow;

/** What the two screens show: the limits of the mode and the count chosen so far, which is always inside them. */
typedef struct HeadcountChoice {
    HeadcountLimits limits;
    Headcount count;
} HeadcountChoice;

/** The most humans of a match, and the rows Screen 1 shows at once. A longer list turns with the cursor. */
enum { HEADCOUNT_LOCAL_MAX = 8, HEADCOUNT_ROWS_SHOWN = 4 };

/** Row ids of both screens. */
enum {
    HEADCOUNT_ID_BACK = 1,
    HEADCOUNT_ID_HUMANS = 40,
    HEADCOUNT_ID_BOTS = 41,
    HEADCOUNT_ID_CONTINUE = 42,
    HEADCOUNT_ID_TOTAL = 50 /* + the fighters the row stands for */
};

/**
 * The limits of Quickmatch and Create Match: 2 to 16 fighters, and a match of bots alone is one.
 * @return The limits.
 */
HeadcountLimits Headcount_MatchLimits(void);

/**
 * The limits of a Trial, which has a human to keep its record.
 * @param seats The most fighters of the Trial, 1 or 2.
 * @return The limits.
 */
HeadcountLimits Headcount_TrialLimits(int seats);

/**
 * Gives what the two screens show. The game writes it before it opens one of them.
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
 * Shares a number of fighters out between humans and bots.
 * @param limits The limits.
 * @param total The fighters, brought inside the limits.
 * @param humans The humans wanted, brought inside what the total leaves.
 * @return The humans, with bots in every other place.
 */
Headcount Headcount_Split(const HeadcountLimits *limits, int total, int humans);

/**
 * Tells whether the rows of Screen 2 have more than one way to share a count out.
 * @param limits The limits.
 * @param count The count.
 * @return True when a row turns.
 */
bool Headcount_Turns(const HeadcountLimits *limits, Headcount count);

/**
 * Turns one row by one and the other the other way, so the fighters stay as many as they are.
 * @param limits The limits.
 * @param count The count, left alone by a turn that finds no room.
 * @param row The row.
 * @param delta Below zero turns down and above zero up, both held at the ends. Zero turns up and wraps, as an accept does.
 * @return True when the count changed.
 */
bool Headcount_Turn(const HeadcountLimits *limits, Headcount *count, HeadcountRow row, int delta);

/**
 * Tells whether every human of a count has a pad of its own in this build.
 * @param count The count.
 * @return True when the match may start.
 */
bool Headcount_Seated(Headcount count);

/**
 * Applies an action of Screen 2 to a count.
 * @param limits The limits.
 * @param count The count.
 * @param action The solved action.
 * @return True for a turn of the HUMANS or the BOTS row, whether it found room or not.
 */
bool Headcount_Act(const HeadcountLimits *limits, Headcount *count, const MwuiAction *action);

/**
 * Reads the fighters a press on Screen 1 chose.
 * @param limits The limits.
 * @param action The solved action.
 * @return The fighters, or -1 for any other action or row.
 */
int Headcount_Chosen(const HeadcountLimits *limits, const MwuiAction *action);

#ifdef __cplusplus
}
#endif

#endif
