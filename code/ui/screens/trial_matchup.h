/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The matchup of a Trial of one fighter, screen 20058, which stands between its map and its match: the fighters of the player in the left
 * console, their rivals in the right one, and between them the arena over ENTER MATCH and GO BACK. No other word stands in the middle. It
 * waits for ENTER MATCH, and GO BACK and back lead to the map. The map of two fighters asks in its drawer (trial_drawer.h) and has no matchup.
 *
 * Each console has two windows. The first fighter of a side has the upper one. The second has the lower one, and three or more share it
 * as faces. A boss is always the first of the rivals.
 *
 * The consoles stand at the edges of the window. The middle grows with the window between 4:3 and 16:9 and keeps its size past both, where
 * the glass beside it takes the rest. A slimmer window gets smaller cells, so the arena never runs under the steel.
 */
#ifndef UI_SCREENS_TRIAL_MATCHUP_H
#define UI_SCREENS_TRIAL_MATCHUP_H

#include <stdbool.h>

#include "ui/mwui_menu.h"
#include "ui/screens/bay_view.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The rows of the screen: ENTER MATCH, GO BACK, and the window on the fighter of each corner. */
enum { MATCHUP_ID_ENTER = 1, MATCHUP_ID_GO_BACK = 2, MATCHUP_ID_FIGHTER = 10 };

/** The corners, as character select numbers them: upper left, upper right, lower left and lower right. */
enum { MATCHUP_CORNERS = 4 };

/** The columns of a page of 4:3, and the whole cells one of 16:9 has more, which are the most the middle gains. */
#define MATCHUP_LEAST ((float)MWUI_PAGE_ROWS * 4.0f / 3.0f)
enum { MATCHUP_GAINS = MWUI_PAGE_ROWS * 16 / 9 - MWUI_PAGE_ROWS * 4 / 3 };

/** How the page takes a window. The cells it gains go to the middle (MwuiGrow) and its bays keep their width. */
[[maybe_unused]] static const MwuiWiden k_matchup_widen = {.least = MATCHUP_LEAST, .consoles = 1, .extra = MATCHUP_GAINS};

/** What a length is more at 16:9 than at 4:3, for each cell the page gains. */
#define MATCHUP_GROWS(from, to) (((to) - (from)) / (float)MATCHUP_GAINS)

/** A box in the middle of the page: its width, its height and its first row at 4:3 and at 16:9. */
#define MATCHUP_MIDDLE(w0, h0, y0, w1, h1, y1)                                                                          \
    .cells = {0.5f * ((float)MWUI_PAGE_COLUMNS - (w0)), (y0), (w0), (h0)},                                              \
    .grow = {.x = -0.5f * MATCHUP_GROWS(w0, w1), .w = MATCHUP_GROWS(w0, w1), .y = MATCHUP_GROWS(y0, y1), .h = MATCHUP_GROWS(h0, h1)}

/** The arena: 474 by 316 pixels of a picture of 1440 by 1080 and 780 by 520 of one of 1920 by 1080, around one row. */
#define MATCHUP_ARENA_MIDDLE 91.7f
#define MATCHUP_ARENA_W0 (474.0f * (float)MWUI_PAGE_ROWS / 1080.0f)
#define MATCHUP_ARENA_H0 (316.0f * (float)MWUI_PAGE_ROWS / 1080.0f)
#define MATCHUP_ARENA_W1 (780.0f * (float)MWUI_PAGE_ROWS / 1080.0f)
#define MATCHUP_ARENA_H1 (520.0f * (float)MWUI_PAGE_ROWS / 1080.0f)
#define MATCHUP_ARENA                                                                                                   \
    MATCHUP_MIDDLE(MATCHUP_ARENA_W0, MATCHUP_ARENA_H0, MATCHUP_ARENA_MIDDLE - 0.5f * MATCHUP_ARENA_H0, MATCHUP_ARENA_W1, \
                   MATCHUP_ARENA_H1, MATCHUP_ARENA_MIDDLE - 0.5f * MATCHUP_ARENA_H1)
[[maybe_unused]] static const BayView k_matchup_arena = {.widen = &k_matchup_widen, MATCHUP_ARENA, .hold = MWUI_HOLD_CENTRE};

/** The windows on the fighters over the plates with their names. */
#define MATCHUP_FIGHTER_H 66.0f
[[maybe_unused]] static const MwuiCells k_matchup_fighters[MATCHUP_CORNERS] = {
    {18, 15, 66, MATCHUP_FIGHTER_H}, {200, 15, 66, MATCHUP_FIGHTER_H}, {18, 128, 66, MATCHUP_FIGHTER_H}, {200, 128, 66, MATCHUP_FIGHTER_H}};

/**
 * Finds the window the game draws the fighter of a corner in.
 * @param corner The corner.
 * @return Its view.
 */
static inline BayView Matchup_FighterView(int corner) {
    const int at = corner % MATCHUP_CORNERS;
    return (BayView){.widen = &k_matchup_widen, .cells = k_matchup_fighters[at], .hold = at % 2 != 0 ? MWUI_HOLD_RIGHT : MWUI_HOLD_LEFT};
}

/** The two sides, and the most fighters of one: as many rivals as a preset has rows for. */
enum { MATCHUP_OWN, MATCHUP_RIVALS, MATCHUP_SIDES };
enum { MATCHUP_SIDE_MOST = 7 };

/**
 * Finds which fighter of a side has a window to itself.
 * @param count The fighters of the side.
 * @param lower Whether the lower window is asked for.
 * @return The place of the fighter in the side, or -1 for a window that is empty or shared.
 */
static inline int Matchup_Alone(int count, bool lower) {
    if (lower) {
        return count == 2 ? 1 : -1;
    }
    return count > 0 ? 0 : -1;
}

/** A fighter. */
typedef struct MatchupFighter {
    char name[40]; /* in capitals */
    int portrait;  /* for UI_PortraitKey */
    int number;    /* of a player, from 1, 0 for everybody else */
    bool bust;     /* the game has a body to draw in the window, else the portrait stands there */
} MatchupFighter;

/** The fighters of one side, in the order they are shown. */
typedef struct MatchupSide {
    int count;
    MatchupFighter fighter[MATCHUP_SIDE_MOST];
} MatchupSide;

/** Who meets whom. */
typedef struct TrialMatchup {
    MatchupSide side[MATCHUP_SIDES];
} TrialMatchup;

/**
 * Reads who meets whom in the match that is about to start. The rivals were seated before the screen opened.
 * @param matchup Receives both sides.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND while no matchup stands.
 * @behavior Implemented by the game in code/game/src/FRONTEND/STAGE/TRIAL_MATCHUP.c.
 */
int G_TrialMatchup(TrialMatchup *matchup);

/** Registers the screen. */
void UI_ScreensMatchup(void);

#ifdef __cplusplus
}
#endif

#endif
