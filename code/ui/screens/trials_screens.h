/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Node ids and the game side reads shared by the trials screens and G_MenuTrialsAction.
 *
 * The trial catalog (10), trial options (15), player stats (16), profile reset confirmation (30), Trials submenu
 * (20020) and Trials controller notice (20021) are UI_Scene trees. The game answers their actions in
 * code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
#ifndef TRIALS_SCREENS_H
#define TRIALS_SCREENS_H

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner ids from screens.h that this slice answers. */
enum {
    TRIALS_OWNER_CATALOG = 10,
    TRIALS_OWNER_OPTIONS = 15,
    TRIALS_OWNER_STATS = 16,
    TRIALS_OWNER_RESET = 30,
    TRIALS_OWNER_SUBMENU = 20020,
    TRIALS_OWNER_NOTICE = 20021
};

/** Screens the trials screens hand over to. Their trees belong to other slices. */
enum {
    TRIALS_NEXT_MAIN = 3,
    TRIALS_NEXT_CHARACTER = 7,
    TRIALS_NEXT_MATCH_START = 25,
    TRIALS_NEXT_PAK_PROFILE = 19
};

/** The trials a catalog lists. */
constexpr int TRIALS_LEVEL_COUNT = 11;

/** Node ids. Level buttons count up from TRIALS_ID_LEVEL_FIRST. */
enum {
    TRIALS_ID_BACK = 1,
    TRIALS_ID_START,
    TRIALS_ID_RULES,
    TRIALS_ID_PLAYER,
    TRIALS_ID_RESET,
    TRIALS_ID_YES,
    TRIALS_ID_NO,
    TRIALS_ID_ONE_PLAYER,
    TRIALS_ID_TWO_PLAYER,
    TRIALS_ID_OK,
    TRIALS_ID_LEVEL_FIRST = 100
};

/** The rule sets the rules row turns through, one per stage preset kind. */
constexpr int TRIALS_RULES_COUNT = 4;

/** What a stats screen can read about one player. */
enum { TRIALS_STAT_KILLS = 0, TRIALS_STAT_DEATHS };

/**
 * Reads one statistic of one player.
 * @param player Local player slot, 0 to 3.
 * @param stat A TRIALS_STAT value.
 * @param value Receives the accumulated count.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a slot or statistic out of range.
 * @behavior Implemented by the game in code/game/src/FRONTEND/STATS/STATS.c.
 */
int G_TrialsStat(int player, int stat, int *value);

/**
 * Reads the choices the trial options screen shows.
 * @param rules Receives the rules choice, 0 to TRIALS_RULES_COUNT minus one.
 * @param level Receives the selected trial, 0 to TRIALS_LEVEL_COUNT minus one.
 * @param player Receives the player whose stats show.
 * @return MOTECH_OK or MOTECH_ERR_INVALID for a missing destination.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
int G_TrialsChoices(int *rules, int *level, int *player);

#ifdef __cplusplus
}
#endif

#endif
