/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Screen owners, row ids and shared state of the scenario, arena, multiplayer and quickmatch setup screens.
 */
#ifndef UI_SCREENS_MATCH_IDS_H
#define UI_SCREENS_MATCH_IDS_H

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner identifiers of the match setup slice, as screens.h numbers them. */
enum {
    MATCH_SCREEN_SCENARIO = 20,
    MATCH_SCREEN_OPTIONS = 21,
    MATCH_SCREEN_PLAYERS = 26,
    MATCH_SCREEN_MULTIPLAYER = 20018,
    MATCH_SCREEN_QUICKMATCH = 20027
};

/** Row identifiers the screens hand to G_MenuMatchAction. Player and humans rows run 1 to 4. */
enum {
    MATCH_ROW_BACK = 1,
    MATCH_ROW_CONFIRM,
    MATCH_ROW_PLAYERS_1,
    MATCH_ROW_PLAYERS_2,
    MATCH_ROW_PLAYERS_3,
    MATCH_ROW_PLAYERS_4,
    MATCH_ROW_CATEGORY,
    MATCH_ROW_ARENA,
    MATCH_ROW_START,
    MATCH_ROW_VERSUS,
    MATCH_ROW_QUICKMATCH,
    MATCH_ROW_HUMANS_1,
    MATCH_ROW_HUMANS_2,
    MATCH_ROW_HUMANS_3,
    MATCH_ROW_HUMANS_4,
    MATCH_ROW_RESULTS_QUIT
};

/** Viewport ids of the four character model panels of the screen 20 results overlay. */
enum {
    MATCH_VIEW_RESULTS_1 = 2001,
    MATCH_VIEW_RESULTS_2,
    MATCH_VIEW_RESULTS_3,
    MATCH_VIEW_RESULTS_4
};

/**
 * Timing and alpha of the screen 20 results overlay, in built frames and alphas of 255.
 * Source: the versus results of the cartridge show four character panels at alpha 210, play the winner voice on frame 20 and
 * blink the banner 6 frames later, fading it 30 alpha a frame.
 */
enum {
    MATCH_RESULTS_PANELS = 4,
    MATCH_RESULTS_PANEL_ALPHA = 210,
    MATCH_RESULTS_BANNER_FRAME = 20,
    MATCH_RESULTS_FADE_FRAME = 26,
    MATCH_RESULTS_FADE_STEP = 30,
    MATCH_RESULTS_NAME_CAPACITY = 16
};

/** Bits Match_ResultsOverlayStep answers: the winner voice plays this frame, the tree must rebuild this frame. */
enum { MATCH_RESULTS_STEP_VOICE = 1, MATCH_RESULTS_STEP_REFRESH = 2 };

/**
 * The banner alpha at a built frame of the overlay.
 * @param tick Built frames since the overlay began.
 * @return 0 before MATCH_RESULTS_BANNER_FRAME, 255 up to MATCH_RESULTS_FADE_FRAME, then 30 less a frame down to 0.
 */
int Match_BannerAlpha(int tick);

/**
 * Starts the results overlay of screen 20.
 * @param winner The winning seat, or -1 for a tie.
 * @param name The winner's name, ignored for a tie.
 */
void Match_ResultsOverlayBegin(int winner, const char *name);

/** Ends the results overlay: screen 20 shows the plain setup page again. */
void Match_ResultsOverlayEnd(void);

/**
 * Reports whether the results overlay covers screen 20.
 * @return 1 while it does, else 0.
 */
int Match_ResultsOverlayActive(void);

/**
 * Advances the overlay one built frame.
 * @return A mask of MATCH_RESULTS_STEP_VOICE and MATCH_RESULTS_STEP_REFRESH, 0 when nothing changes.
 */
int Match_ResultsOverlayStep(void);

/**
 * The banner alpha the overlay shows now.
 * @return 0 to 255.
 */
int Match_ResultsOverlayBannerAlpha(void);

/** Longest arena name the scenario screen shows, with its terminator. */
enum { MATCH_ARENA_NAME_CAPACITY = 64 };

/** The player count, arena category and arena entry the setup screens show. The game side owns every change. */
typedef struct MatchState {
    int players;
    int category;
    int category_count;
    int selection;
    int selection_count;
    char arena[MATCH_ARENA_NAME_CAPACITY]; /* the name of the entry, set with it */
} MatchState;

/**
 * The one match setup state both the screen text and the game action read.
 * @return Process wide state, never null.
 */
MatchState *Match_StateGet(void);

/**
 * Reads the arena catalogue sizes into the state when the scenario screen first builds, and plays its open cue.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Setup_Prepare(void);

#ifdef __cplusplus
}
#endif

#endif
