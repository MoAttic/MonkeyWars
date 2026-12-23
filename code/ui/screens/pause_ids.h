/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ids shared by the pause screen trees and the game side pause actions.
 *
 * The trees in pause_screens.c name rows by these ids. G_MenuPauseAction receives them back in a MwuiAction and acts on
 * the game state. The tree reads the game only through G_PauseSnapshot, so it holds no game state of its own.
 */
#ifndef UI_SCREENS_PAUSE_IDS_H
#define UI_SCREENS_PAUSE_IDS_H

#include "ui/mwui_input.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The screens of this slice, the owner ids of screens.h. */
enum {
    PAUSE_SCREEN_ROOT = 1,     /* the pause bay root */
    PAUSE_SCREEN_COMPACT = 11, /* the compact options page */
    PAUSE_SCREEN_MATCH = 14,   /* the match menu over the paused view */
    PAUSE_SCREEN_TAB = 22,     /* the pause tabs page */
    PAUSE_SCREEN_RULES = 23,   /* the rule toggles */
    PAUSE_SCREEN_START = 25,   /* the match start notice */
    PAUSE_SCREEN_QUIT = 31,    /* the quit confirmation */
    PAUSE_SCREEN_SKIP = 32     /* the skip map or shuffle confirmation */
};

/** The screens this slice opens or leaves for that other slices own. */
enum {
    PAUSE_EXIT_MAIN_MENU = 3,
    PAUSE_EXIT_TRIAL_CATALOG = 10,
    PAUSE_EXIT_TRIAL_MAP = 15,
    PAUSE_EXIT_MULTIPLAYER_SETUP = 20,
    PAUSE_PAGE_VIDEO = 20002,
    PAUSE_PAGE_BINDINGS = 20003,
    PAUSE_PAGE_PLAYER = 20004,
    PAUSE_PAGE_ADVANCED_VIDEO = 20007
};

/** The node ids of the rows. Each is unique over all eight screens. */
enum {
    PAUSE_ROW_RESUME = 101,
    PAUSE_ROW_OPTIONS,
    PAUSE_ROW_SKIP,
    PAUSE_ROW_QUIT,

    PAUSE_ROW_YES = 111,
    PAUSE_ROW_NO,

    PAUSE_ROW_TABS = 121,
    PAUSE_ROW_PAGE_BINDINGS,
    PAUSE_ROW_PAGE_PLAYER,
    PAUSE_ROW_PAGE_VIDEO,
    PAUSE_ROW_TAB_GAMMA,
    PAUSE_ROW_TAB_BACK,
    PAUSE_ROW_BAY_VIEW,
    PAUSE_ROW_TAB_MUSIC,
    PAUSE_ROW_TAB_SOUND_FX,

    PAUSE_ROW_BLOOD = 141,
    PAUSE_ROW_LAYOUT,
    PAUSE_ROW_GAMMA,
    PAUSE_ROW_CONTROLS,
    PAUSE_ROW_COMPACT_BACK,

    PAUSE_ROW_LAPS = 151,
    PAUSE_ROW_PLAYERS,
    PAUSE_ROW_OTHER,
    PAUSE_ROW_SCORE,
    PAUSE_ROW_COUNT,
    PAUSE_ROW_MATCH_START,
    PAUSE_ROW_MATCH_BACK,

    PAUSE_ROW_CHEAT0 = 161,
    PAUSE_ROW_CHEAT1,
    PAUSE_ROW_CHEAT2,
    PAUSE_ROW_CHEAT3,
    PAUSE_ROW_RULES_BACK,

    PAUSE_ROW_NOTICE_START = 171
};

/** The tabs of the pause tabs page, in the order its selector turns through them. */
enum { PAUSE_TAB_SOUND = 0, PAUSE_TAB_CONTROLS, PAUSE_TAB_GAME, PAUSE_TAB_VIDEO, PAUSE_TAB_COUNT };

/** What the skip row of the pause root is. */
enum { PAUSE_SKIP_HIDDEN = 0, PAUSE_SKIP_MAP, PAUSE_SKIP_SHUFFLE };

/** The most the gamma slider holds, and the step of one turn. */
enum { PAUSE_GAMMA_MAX = 255, PAUSE_GAMMA_STEP = 17 };

/** The most a volume slider of the sound tab holds. */
enum { PAUSE_VOLUME_MAX = 255 };

/** The most a numeric match row holds. */
enum { PAUSE_MATCH_VALUE_MAX = 100 };

/** The cheats the rule page lists. */
enum { PAUSE_CHEAT_COUNT = 4 };

/** The game state the trees show, copied by G_PauseSnapshot. */
typedef struct PauseView {
    int skip_row;                        /* PAUSE_SKIP_* */
    int tab;                             /* PAUSE_TAB_*, the tab the console shows */
    int blood;                           /* 0 or 1 */
    int layout;                          /* 0 or 1 */
    int gamma;                           /* 0 to PAUSE_GAMMA_MAX */
    int music, sound_fx;                 /* the two volumes, 0 to PAUSE_VOLUME_MAX */
    int laps, players, other, score;     /* the numeric match rows */
    int count, count_min, count_cap;     /* the player count and the fewest and most it takes */
    int match_row_off[4];                /* 1 for a numeric row the match kind does not use, in laps, players, other, score order */
    int cheat_on[PAUSE_CHEAT_COUNT];
    int cheat_locked[PAUSE_CHEAT_COUNT];
    int cheat_need[PAUSE_CHEAT_COUNT];
    int cheat_total;
    int quick;                           /* 1 while the notice opens a Quickmatch match */
} PauseView;

/**
 * Copies the game state the pause trees show.
 * @param view Receives the snapshot.
 */
void G_PauseSnapshot(PauseView *view);

/**
 * Opens the pause bay over the running match.
 * @behavior Stops the match audio, saves the controller setup, pauses the match clock and opens screen 1.
 * @return MOTECH_OK or the status of UI_ScreenOpen.
 */
int G_PauseOpen(void);

/**
 * Opens the Rumble Pak notice, screen 25, and plays its whoosh when Quickmatch opened it.
 * @return MOTECH_OK or the status of UI_ScreenOpen.
 */
int G_PauseOpenMatchStart(void);

/** The pause bay root and its confirmations, screens 1, 31 and 32. */
int G_PauseRootAction(int owner, const MwuiAction *action);
/** Opens the pause tabs page, screen 22, on its first tab. */
int G_PauseTabOpen(void);
/** The pause tabs page, screen 22. */
int G_PauseTabAction(const MwuiAction *action);
/**
 * Sets a slider or the tab selector of the pause tabs page straight to a level from 0 to 1.
 * @param id PAUSE_ROW_TAB_GAMMA, PAUSE_ROW_TAB_MUSIC, PAUSE_ROW_TAB_SOUND_FX or PAUSE_ROW_TABS.
 * @param level 0 to 1.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int G_PauseTabSetLevel(int id, float level);
/**
 * Sets the gamma slider of the compact options page straight to a level from 0 to 1.
 * @param id PAUSE_ROW_GAMMA.
 * @param level 0 to 1.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int G_PauseCompactSetLevel(int id, float level);
/** The compact options page, screen 11. */
int G_PauseCompactAction(const MwuiAction *action);
/** The match menu, screen 14. */
int G_PauseMatchAction(const MwuiAction *action);
/** The rule toggles, screen 23. */
int G_PauseRulesAction(const MwuiAction *action);
/** The match start notice, screen 25. */
int G_PauseStartAction(const MwuiAction *action);
/** Shows the pause bay root again after a page that was opened from it closes. */
int G_PauseShowRoot(void);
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
