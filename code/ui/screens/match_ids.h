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
    MATCH_ROW_HUMANS_4
};

/** The player count, arena category and arena entry the setup screens show. The game side owns every change. */
typedef struct MatchState {
    int players;
    int category;
    int category_count;
    int selection;
    int selection_count;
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
