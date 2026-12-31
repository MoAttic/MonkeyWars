/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ids shared by the pause screen trees and the game side pause actions.
 *
 * The trees in pause_screens.c name rows by these ids. G_MenuPauseAction receives them back in a MwuiAction and acts on
 * the game state. The tree reads the game only through G_PauseSnapshot, so it holds no game state of its own.
 */
#ifndef UI_SCREENS_PAUSE_IDS_H
#define UI_SCREENS_PAUSE_IDS_H

#include "ui/menu_transition.h"
#include "ui/mwui_input.h"
#include "ui/screens/console_frame.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The screens of this slice, the owner ids of screens.h. */
enum {
    PAUSE_SCREEN_ROOT = 1,     /* the pause bay root */
    PAUSE_SCREEN_MATCH = 14,   /* the match menu over the paused view */
    PAUSE_SCREEN_RULES = 23,   /* the rule toggles */
    PAUSE_SCREEN_START = 25,   /* the match start notice */
    PAUSE_SCREEN_QUIT = 31,    /* the quit confirmation */
    PAUSE_SCREEN_SKIP = 32     /* the skip map confirmation */
};

/** The screens this slice opens or leaves for that other slices own. */
enum {
    PAUSE_EXIT_MAIN_MENU = 3,
    PAUSE_EXIT_TRIAL_CATALOG = 10,
    PAUSE_EXIT_TRIAL_MAP = 15,
    PAUSE_EXIT_MULTIPLAYER_SETUP = 20,
    PAUSE_PAGE_OPTIONS = 20001
};

/** The node ids of the rows. Each is unique over all six screens. */
enum {
    PAUSE_ROW_RESUME = 101,
    PAUSE_ROW_OPTIONS = 102,
    PAUSE_ROW_SKIP = 103,
    PAUSE_ROW_QUIT = 104,

    PAUSE_ROW_YES = 111,
    PAUSE_ROW_NO = 112,

    PAUSE_ROW_LAPS = 151,
    PAUSE_ROW_PLAYERS = 152,
    PAUSE_ROW_OTHER = 153,
    PAUSE_ROW_SCORE = 154,
    PAUSE_ROW_COUNT = 155,
    PAUSE_ROW_MATCH_START = 156,
    PAUSE_ROW_MATCH_BACK = 157,

    PAUSE_ROW_CHEAT0 = 161,
    PAUSE_ROW_CHEAT1 = 162,
    PAUSE_ROW_CHEAT2 = 163,
    PAUSE_ROW_CHEAT3 = 164,
    PAUSE_ROW_RULES_BACK = 165,

    PAUSE_ROW_NOTICE_START = 171
};

/** What the skip row of the pause root is. */
enum { PAUSE_SKIP_HIDDEN = 0, PAUSE_SKIP_MAP };

/** The most a numeric match row holds. */
enum { PAUSE_MATCH_VALUE_MAX = 100 };

/** What the match start notice stands in: a box on the rock for a Quickmatch, which has no setup page, or the steel console of
 * the setup pages with the arena of the match or the trial, or the glass of a Gauntlet, in its lower bay. A trial keeps the
 * bays of its mission tree: the fighter turning beside the rack of their loadout, with the arena below or, in a trial for two,
 * the second fighter and their rack. */
enum { PAUSE_NOTICE_BOX = 0, PAUSE_NOTICE_ARENA, PAUSE_NOTICE_GAUNTLET, PAUSE_NOTICE_TRIAL };

/** The node id of the arena view of the match start notice. */
enum { PAUSE_VIEW_NOTICE_ARENA = 181 };

/** The node ids of the fighter views of the match start notice of a trial, the second one in a trial for two. */
enum { PAUSE_VIEW_NOTICE_FIGHTER = 182, PAUSE_VIEW_NOTICE_SECOND = 183 };

/**
 * Tells whether the HUD of a paused match shows under a menu. It stands beside the pause bay and its confirmations, as on the
 * cartridge, and is off under every other page, which would show it through its glass.
 * @param top The screen on top of the menu layer, negative for none.
 * @return true when the HUD is drawn.
 */
static inline bool PauseShowsHud(int top) {
    const bool question = top == PAUSE_SCREEN_QUIT || top == PAUSE_SCREEN_SKIP;
    return question || top < 0 || top == PAUSE_SCREEN_ROOT;
}

/** The cheats the rule page lists. */
enum { PAUSE_CHEAT_COUNT = 4 };

/** The game state the trees show, copied by G_PauseSnapshot. */
typedef struct PauseView {
    int skip_row;                        /* PAUSE_SKIP_* */
    int laps, players, other, score;     /* the numeric match rows */
    int count, count_min, count_cap;     /* the player count and the fewest and most it takes */
    int match_row_off[4];                /* 1 for a numeric row the match kind does not use, in laps, players, other, score order */
    int cheat_on[PAUSE_CHEAT_COUNT];
    int cheat_locked[PAUSE_CHEAT_COUNT];
    int cheat_need[PAUSE_CHEAT_COUNT];
    int cheat_total;
    int notice;                          /* PAUSE_NOTICE_* */
    bool notice_leaves;                  /* the match starts: the box of the notice folds away and leaves the rock */
    int fighters;                        /* of a trial's notice: 1 with the arena below, 2 with a fighter in each bay */
    bool narrow;                         /* of a trial's notice: its bays keep the width of those of the map it stands over */
    ConsoleLoadout loadout[CONSOLE_FRAME_FIGHTERS]; /* their racks */
} PauseView;

/**
 * Copies the game state the pause trees show.
 * @param view Receives the snapshot.
 */
void G_PauseSnapshot(PauseView *view);

struct Shared_PlayerSettingsRecord;

/**
 * Opens the pause bay over the running match.
 * @behavior Saves the controller setup, raises the menu reason of the game's pause and opens screen 1.
 * @param record The settings of the player who paused.
 * @return MOTECH_OK or the status of UI_ScreenOpen.
 */
int G_PauseOpen(const struct Shared_PlayerSettingsRecord *record);

/**
 * Tells whether a match shows the Rumble Pak notice before it starts, which g_rumbleNotice asks for.
 * @return True when it does.
 */
bool G_PauseShowsNotice(void);

/**
 * Starts the configured match: from the Rumble Pak notice, screen 25, when G_PauseShowsNotice tells so, else at once with the
 * sweep that leaves the notice, over the page that stands. Every match a menu starts goes through here.
 * @return MOTECH_OK, the status of UI_ScreenOpen, or the refusal of the whoosh, which leaves the page as it was.
 */
int G_PauseOpenMatchStart(void);

/**
 * Tells what the match start notice stands in for the match it is about to start.
 * @return PAUSE_NOTICE_BOX, PAUSE_NOTICE_ARENA, PAUSE_NOTICE_GAUNTLET or PAUSE_NOTICE_TRIAL.
 */
int G_PauseNoticeKind(void);

/**
 * Tells whether the box of a Quickmatch notice folds away under the sweep that starts its match.
 * @return true from the accept of the notice until its match starts.
 */
bool G_PauseNoticeLeaves(void);

/** What a sweep does once the screen is black. It opens the screen that follows, or calls G_PauseHoldBlack and starts a match. */
typedef int PauseArrival(void);

/**
 * Sounds the whoosh and sweeps the screen to black, then runs its arrival. The black lifts once the screen the arrival
 * opened has taken the place of the one before. A sweep already running takes no second one.
 * @param sweep The sweep.
 * @param arrival Runs behind the black. Any status but MOTECH_OK stops the game.
 * @return MOTECH_OK, or the status of the refused cue, which starts nothing.
 */
int G_PauseSweep(MenuSweep sweep, PauseArrival *arrival);

/** Holds the screen black from an arrival that starts a match until the session leaves its mode. */
void G_PauseHoldBlack(void);

/**
 * Sweeps from the pause bay to a page.
 * @param page The screen owner the sweep leads to.
 * @return As G_PauseSweep.
 */
int G_PauseSweepTo(int page);

/**
 * Sweeps from a page back to the pause bay, which stands under it.
 * @param page The screen owner the sweep closes.
 * @return As G_PauseSweep.
 */
int G_PauseSweepBack(int page);

/** Steps the running sweep by a step of time and runs its arrival when it ends. */
void G_PauseStartTick(double seconds);

/**
 * Tells whether the screen stays black between the end of the wipe and the fade in of the match.
 * @return True until the session leaves the mode the sweep ended in.
 */
bool G_PauseStartBlack(void);

/** The pause bay root and its confirmations, screens 1, 31 and 32. */
int G_PauseRootAction(int owner, const MwuiAction *action);
/** The match menu, screen 14. */
int G_PauseMatchAction(const MwuiAction *action);
/** The rule toggles, screen 23. */
int G_PauseRulesAction(const MwuiAction *action);
/** The match start notice, screen 25. */
int G_PauseStartAction(const MwuiAction *action);
/** Releases the match under the pause screens so a new match or the exit screen may open. */
void G_PauseReleaseMatch(void);

/** Whether the running match was started by Quickmatch. Read by the pause root and the results screen. */
int Menu_IsQuickmatchMatch(void);

/** Marks that the next match start comes from Quickmatch, or clears the mark. */
void Menu_SetQuickmatchOptionsTransition(int active);

/**
 * Resolves the screen a match exit opens.
 * @param screen The screen the exit would open.
 * @return Screen 3 for a Quickmatch match whose exit would open screen 20, else screen.
 */
int Menu_ResolveMatchExitScreen(int screen);

#ifdef __cplusplus
}
#endif

#endif
