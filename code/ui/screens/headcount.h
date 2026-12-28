/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who plays a match: the humans and the bots, the limits of a mode on both, and the two pages that ask for them. The
 * first page asks for the local players, the second turns HUMANS and BOTS, one row each. A turn of one row moves the other as far
 * as it takes to keep their sum inside the limits.
 */
#ifndef UI_SCREENS_HEADCOUNT_H
#define UI_SCREENS_HEADCOUNT_H

#include <stdbool.h>

#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The humans and the bots of a match. All zeros is a count nobody chose yet. */
typedef struct Headcount {
    int humans, bots;
} Headcount;

/** What a mode allows. */
typedef struct HeadcountLimits {
    int min_humans, max_humans;
    int max_bots;
    int min_total, max_total; /* of humans and bots together */
    int fill;                 /* bots fill a fresh count up to this many fighters */
} HeadcountLimits;

/** The row a turn is for. */
typedef enum HeadcountRow { HEADCOUNT_HUMANS, HEADCOUNT_BOTS } HeadcountRow;

/** The most local players the first page offers. */
enum { HEADCOUNT_LOCAL_MAX = 8 };

/** Row ids of both pages. They are apart from the other ids of the match and the Trials pages, whose Go Back is 1 too. */
enum {
    HEADCOUNT_ID_BACK = 1,
    HEADCOUNT_ID_HUMANS = 40,
    HEADCOUNT_ID_BOTS = 41,
    HEADCOUNT_ID_START = 42,
    HEADCOUNT_ID_LOCAL = 50 /* + the local players the row stands for */
};

/**
 * The limits of Quickmatch and Match Setup: 2 to 16 fighters, and a match of bots alone is one.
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
 * Tells whether a count is inside its limits.
 * @param limits The limits.
 * @param count The count.
 * @return True when it is.
 */
bool Headcount_Fits(const HeadcountLimits *limits, Headcount count);

/**
 * Gives the count the second page opens on.
 * @param limits The limits.
 * @param humans The local players chosen, brought inside the limits.
 * @return The humans with the bots that fill the match.
 */
Headcount Headcount_Start(const HeadcountLimits *limits, int humans);

/**
 * Turns one row by one and moves the other so that the sum stays inside the limits.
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
 * Applies an action of the second page to a count.
 * @param limits The limits.
 * @param count The count.
 * @param action The solved action.
 * @return True for a turn of the HUMANS or the BOTS row, whether it found room or not.
 */
bool Headcount_Act(const HeadcountLimits *limits, Headcount *count, const MwuiAction *action);

/**
 * Reads the local players a press on the first page chose.
 * @param limits The limits.
 * @param action The solved action.
 * @return The local players, or -1 for any other action or row.
 */
int Headcount_Chosen(const HeadcountLimits *limits, const MwuiAction *action);

/**
 * Builds the first page: LOCAL PLAYERS and one row for each number the limits allow.
 * @param limits The limits.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on one player.
 * @return The root, which stays until the next build.
 */
const MwuiNode *Headcount_LocalPage(const HeadcountLimits *limits, int *focus_id);

/**
 * Builds the second page: HUMANS, BOTS, Start Game and Go Back. With more humans than pads a line says so and Start Game is dim.
 * @param title_key The text key of a line above the rows, or nullptr for none.
 * @param count The count.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus: an open starts on Start Game.
 * @return The root, which stays until the next build.
 */
const MwuiNode *Headcount_SetupPage(const char *title_key, Headcount count, int *focus_id);

/**
 * Answers the words of both pages.
 * @param count The count.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key of another page.
 */
const char *Headcount_Text(Headcount count, const char *key);

#ifdef __cplusplus
}
#endif

#endif
