/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ids, exits and whoosh sweep shared by the title screens and G_MenuTitleAction.
 */
#ifndef UI_SCREENS_TITLE_STATE_H
#define UI_SCREENS_TITLE_STATE_H

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owners this slice registers. */
enum {
    TITLE_OWNER_BOOT = 0,
    TITLE_OWNER_BACKDROP = 2,
    TITLE_OWNER_MAIN = 3,
    TITLE_OWNER_SCROLL = 9,
    TITLE_OWNER_PRESS = 24,
    TITLE_OWNER_SIX = 27,
    TITLE_OWNER_PAIR = 33
};

/** Node ids of the focusable rows of the title screens. */
enum {
    TITLE_ID_NONE = 0,
    TITLE_ID_LEGAL_CONTINUE = 100,
    TITLE_ID_PRESS = 200,
    TITLE_ID_MAIN_ONE_PLAYER = 300,
    TITLE_ID_MAIN_MULTIPLAYER,
    TITLE_ID_MAIN_TRIALS,
    TITLE_ID_MAIN_CATALOG,
    TITLE_ID_MAIN_STATS,
    TITLE_ID_MAIN_OPTIONS,
    TITLE_ID_MAIN_PAK,
    TITLE_ID_MAIN_QUIT,
    TITLE_ID_SCROLL_CHEATS = 400,
    TITLE_ID_SCROLL_SETTINGS,
    TITLE_ID_SCROLL_BACK,
    TITLE_ID_SIX_FIRST = 500, /* six rows: TITLE_ID_SIX_FIRST to TITLE_ID_SIX_FIRST + 5, the last one is Back */
    TITLE_ID_PAIR_RESET = 600,
    TITLE_ID_PAIR_KEEP
};

/** Where the whoosh sweep leaves to once it has covered the main menu. */
typedef enum TitleExit {
    TITLE_EXIT_NONE = 0,
    TITLE_EXIT_TITLE,
    TITLE_EXIT_QUIT
} TitleExit;

/** The phase of the whoosh sweep. */
typedef enum TitleWhooshPhase {
    TITLE_WHOOSH_IDLE = 0,
    TITLE_WHOOSH_SWEEP,
    TITLE_WHOOSH_HOLD,
    TITLE_WHOOSH_DONE
} TitleWhooshPhase;

/** Frames of the sweep: frame 0 to TITLE_WHOOSH_LAST_FRAME, the last one solid. */
enum { TITLE_WHOOSH_LAST_FRAME = 12 };

/** The cue the sweep sounds. */
enum { TITLE_WHOOSH_CUE = 3715 };

/**
 * Starts the whoosh sweep toward an exit.
 * @param exit TITLE_EXIT_TITLE or TITLE_EXIT_QUIT.
 * @return 1 when the sweep started, 0 when one is already running or the exit is TITLE_EXIT_NONE.
 */
int TitleWhoosh_Start(TitleExit exit);

/**
 * Stops the sweep and forgets the exit.
 */
void TitleWhoosh_Reset(void);

/**
 * Advances the sweep one game tick.
 * @param sounding Non zero while the whoosh voice still sounds.
 * @return The exit to run now, or TITLE_EXIT_NONE while the sweep or the hold goes on.
 * @behavior One frame a tick whatever the picture rate. TITLE_EXIT_TITLE runs when the sweep ends. TITLE_EXIT_QUIT waits
 *           for sounding to turn zero so closing the game does not cut the cue.
 */
TitleExit TitleWhoosh_Step(int sounding);

/**
 * Puts a finished sweep back in its hold so the next step offers the exit again.
 * @behavior Does nothing unless the sweep is done. The title fade uses it when a mode change in flight refused the exit.
 */
void TitleWhoosh_Retry(void);

/**
 * The phase of the sweep.
 * @return One of TitleWhooshPhase.
 */
TitleWhooshPhase TitleWhoosh_Phase(void);

/**
 * The frame the screen shows.
 * @return 0 to TITLE_WHOOSH_LAST_FRAME, TITLE_WHOOSH_LAST_FRAME in the hold.
 */
int TitleWhoosh_Frame(void);

/**
 * Prepares the game state for a fresh main menu: clears seats, profiles and the cup category.
 * Defined by the game side in code/game/src/MENU/TITLE/MENU_TITLEACTION.c. Every path that opens the main menu calls it
 * first.
 */
void G_MenuTitleEnter(void);

/**
 * Runs one game tick of the title screens: steps the whoosh sweep, refreshes the main menu and runs the exit.
 * Defined in code/game/src/MENU/TITLE/MENU_TITLEACTION.c and called once a game tick by the frame loop.
 */
void G_MenuTitleTick(void);

#ifdef __cplusplus
}
#endif

#endif
