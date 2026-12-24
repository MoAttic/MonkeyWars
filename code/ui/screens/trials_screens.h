/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Node ids and the game side reads shared by the trials screens and G_MenuTrialsAction.
 *
 * The trial map (10, and 15 after the loadouts of two players), Badges (16), Trials submenu (20020) and Trials controller notice (20021)
 * are UI_Scene trees. The game answers their actions in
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

/** Owner id of the cartridge's Badges screen, the page Player Stats opens. */
constexpr int BADGES_OWNER = 16;

/** The counts the Badges screen reads for one player. */
enum { BADGES_STAT_KILLS, BADGES_STAT_DEATHS, BADGES_STAT_WINS, BADGES_STAT_MEDALS };

/** The players the Badges screen steps through, and the medals the cartridge counts out of. */
constexpr int BADGES_PLAYERS = 4;
constexpr int BADGES_MEDAL_TOTAL = 50;

/** Screens the trials screens hand over to. Their trees belong to other slices. */
enum {
    TRIALS_NEXT_MAIN = 3,
    TRIALS_NEXT_CHARACTER = 7,
    TRIALS_NEXT_MATCH_START = 25,
    TRIALS_NEXT_PAK_PROFILE = 19
};

/** The trials of the game, all of them on the trial map. */
constexpr int TRIALS_LEVEL_COUNT = 36;

/** Node ids. The cells of the trial map count up from TRIALS_ID_LEVEL_FIRST. */
enum {
    TRIALS_ID_BACK = 1,
    TRIALS_ID_ONE_PLAYER,
    TRIALS_ID_TWO_PLAYER,
    TRIALS_ID_OK,
    BADGES_ID_PLAYER,
    TRIALS_ID_VIEW_UPPER, /* the upper bay of the Machine Console Frame: the portrait or the map */
    TRIALS_ID_VIEW_LOWER, /* the lower bay: the 3D arena preview */
    TRIALS_ID_LEVEL_FIRST = 100
};

/** What the trial map shows. */
typedef struct TrialsCatalog {
    bool open[TRIALS_LEVEL_COUNT]; /* the trials the player may choose */
    int focus;                     /* the trial the cursor starts on, always an open one */
} TrialsCatalog;

/**
 * Reads the trial map of the play mode in force from the profile of the first seated player.
 * @param catalog Receives the map.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing destination or a play mode with no trials, or MOTECH_ERR_NOT_FOUND
 *         when the pack lacks the presets or the name of a trial.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
int G_TrialsCatalog(TrialsCatalog *catalog);

/**
 * Reads the name of the trial under the cursor.
 * @return The name of its level in capitals, valid until the cursor moves.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
const char *G_TrialsName(void);

/**
 * Reads the player the Badges screen shows.
 * @param player Receives the player slot, 0 to BADGES_PLAYERS minus one.
 * @return MOTECH_OK or MOTECH_ERR_INVALID for a missing destination.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
int G_BadgesChoices(int *player);

/**
 * Reads one accumulated count of one local player for the Badges screen.
 * @param player Local player slot, 0 to BADGES_PLAYERS minus one.
 * @param stat BADGES_STAT_KILLS, BADGES_STAT_DEATHS, BADGES_STAT_WINS or BADGES_STAT_MEDALS.
 * @param value Receives the count.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a slot, statistic or destination out of range.
 * @behavior Implemented by the game in code/game/src/FRONTEND/STATS/STATS.c.
 */
int G_BadgesStat(int player, int stat, int *value);

#ifdef __cplusplus
}
#endif

#endif
