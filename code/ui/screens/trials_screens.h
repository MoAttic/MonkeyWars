/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Node ids and the game side reads shared by the trials screens and G_MenuTrialsAction.
 *
 * The trial catalog (10), trial options (15), Trials submenu (20020) and Trials controller notice (20021) are UI_Scene
 * trees. The game answers their actions in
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
    TRIALS_ID_ONE_PLAYER,
    TRIALS_ID_TWO_PLAYER,
    TRIALS_ID_OK,
    TRIALS_ID_LEVEL_FIRST = 100
};

/**
 * Reads the choice the trial options screen shows.
 * @param level Receives the selected trial, 0 to TRIALS_LEVEL_COUNT minus one.
 * @return MOTECH_OK or MOTECH_ERR_INVALID for a missing destination.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
int G_TrialsChoices(int *level);

#ifdef __cplusplus
}
#endif

#endif
