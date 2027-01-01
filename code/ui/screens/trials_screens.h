/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Node ids and the game side reads shared by the trials screens and G_MenuTrialsAction.
 *
 * The mission tree or the map of a run (10, and 15 after the loadouts of two players), the list of the Trials
 * (20020), the Trials notice (20021), the quit question of the tree (20047) and the matchup before a match (20058) are UI_Scene trees. The game answers their actions in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
#ifndef TRIALS_SCREENS_H
#define TRIALS_SCREENS_H

#include "qcommon/com_pakname.h"
#include "qcommon/com_seat.h"
#include "ui/screens/console_frame.h"
#include <stdbool.h>
#include <stdint.h>


#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner ids from screens.h that this slice answers. */
enum {
    TRIALS_OWNER_CATALOG = 10,
    TRIALS_OWNER_OPTIONS = 15,
    TRIALS_OWNER_SUBMENU = 20020,
    TRIALS_OWNER_NOTICE = 20021,
    TRIALS_OWNER_QUIT = 20047,
    TRIALS_OWNER_INTRO = 20057, /* the intro of a new climb of The Netherscape */
    TRIALS_OWNER_MATCHUP = 20058 /* who meets whom, before the match of a Trial of one fighter (trial_matchup.h) */
};

/** The counts of the cartridge the pages of HONORS read for one player. */
enum { BADGES_STAT_KILLS, BADGES_STAT_DEATHS, BADGES_STAT_WINS, BADGES_STAT_MEDALS, BADGES_STAT_ICONS };

/** The local players whose counts the cartridge keeps, and what it counts medals and icons out of. */
constexpr int BADGES_PLAYERS = COM_SEAT_LOCAL_MAX;
constexpr int BADGES_MEDAL_TOTAL = 50;
constexpr int BADGES_ICON_TOTAL = 36;

/** Screens the trials screens hand over to. Their trees belong to other slices. */
enum {
    TRIALS_NEXT_MAIN = 3,
    TRIALS_NEXT_CHARACTER = 7,
    TRIALS_NEXT_OPTIONS = 20001 /* the Options page, which the strap of the mission tree opens */
};

/** The trials of the game, all of them stages of the mission tree. */
constexpr int TRIALS_LEVEL_COUNT = 36;

/** The seats a trial is played from. */
constexpr int TRIALS_FIGHTERS = 2;

/** Node ids. The stages of the mission tree count up from TRIALS_ID_LEVEL_FIRST. */
enum {
    TRIALS_ID_BACK = 1,
    TRIALS_ID_OK = 4,
    TRIALS_ID_VIEW_UPPER = 6, /* the upper bay: the fighter of the first player */
    TRIALS_ID_VIEW_SECOND = 5, /* the lower bay of a map of two: the fighter of the second player */
    TRIALS_ID_VIEW_LOWER = 7, /* the lower bay, where the options over a map of one show its arena */
    TRIALS_ID_OPTIONS = 8,    /* the strap of the mission tree or a row in the drawer of a run, which opens the options over the map */
    TRIALS_ID_YES = 9,        /* leaves the tree for the main menu */
    TRIALS_ID_NO = 10,        /* stays on the tree */
    TRIALS_ID_LOADOUT = 12,   /* in the drawer of a run: opens the weapon chooser over the map */
    TRIALS_ID_INVENTORY = 13, /* in the drawer of a run: opens the items over the map */
    TRIALS_ID_CONSOLE = 15,   /* the steel that takes the pointer from what lies under it and does nothing */
    TRIALS_ID_PULL = 16,      /* the strap of a run: slides the drawer out and in */
    TRIALS_ID_VIEW_MATCHUP = 18, /* the window on the arena between the two consoles of the matchup */
    TRIALS_ID_ENTER = 19,     /* in the drawer of a map of two: starts the match of the chosen stage */
    TRIALS_ID_GO_BACK = 20,   /* under it: slides the drawer in, and the map stands as before */
    TRIALS_ID_LEVEL_FIRST = 100,
    TRIALS_ID_LIST_FIRST = 1000, /* plus the place in the list of the Trials */
    TRIALS_ID_PEEK_UP = 2000,    /* the map of a run: a step up past the last open room moves the camera */
    TRIALS_ID_PEEK_DOWN = 2001,  /* and a step down brings it back */
    TRIALS_ID_ROOM_FIRST = 100000 /* plus the number of a room of a run */
};

/** The entries of the list the page shows at once. A longer list turns with the cursor. */
constexpr int TRIALS_LIST_ROWS = 6;

/** The list of the Trials. */
typedef struct TrialsList {
    int count;
    int place; /* the entry chosen last, 0 for none yet */
} TrialsList;

/** The two lines of the Trials notice. */
typedef struct TrialsNotice {
    const char *head, *body;
} TrialsNotice;

/**
 * Reads the list of the Trials.
 * @param list Receives it.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a missing destination.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c, as the three below.
 */
int G_TrialsList(TrialsList *list);

/** Names an entry of the list in capitals, nullptr past its end. */
const char *G_TrialsListTitle(int place);

/** Tells whether nobody can choose an entry of the list, which is so for one that is disabled and for a place past its end. */
bool G_TrialsListDisabled(int place);

/** Reads the words of the notice, which says that Player 2 has no controller. */
TrialsNotice G_TrialsNotice(void);

/** How a stage stands on the mission tree, dimmest first. */
typedef enum TrialStage {
    TRIAL_STAGE_HIDDEN = 0, /* the character never meets it, or the fog of a run lies over it: it is not drawn */
    TRIAL_STAGE_LOST,       /* a room of a run that was left behind: dim, and every link to it is broken */
    TRIAL_STAGE_SHUT,       /* drawn and not open yet */
    TRIAL_STAGE_PENDING,    /* open and not finished */
    TRIAL_STAGE_FINISHED
} TrialStage;

/** The stages the four directions lead to, negative for none. */
typedef struct TrialNeighbours {
    int right, left, up, down;
} TrialNeighbours;

struct TrialMap;

/** What the mission tree shows. */
typedef struct TrialsCatalog {
    const struct TrialMap *map; /* the map of a run, or nullptr for the mission tree, whose stages follow */
    TrialStage stage[TRIALS_LEVEL_COUNT];
    TrialNeighbours next[TRIALS_LEVEL_COUNT];
    int focus;                            /* the trial the cursor starts on, always an open one */
    int fighters;                         /* 1, with the stage under the cursor in the lower bay, or 2 with a bay each */
    ConsoleLoadout loadout;               /* the rack of one fighter on the mission tree. Two have none, and neither has one of a run */
} TrialsCatalog;

/**
 * Reads the mission tree of the play mode in force from the profile of the first seated player.
 * @param catalog Receives the tree.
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
 * Reads what the trial under the cursor plays.
 * @return The mode in capitals, valid until the next call.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
const char *G_TrialsMode(void);

/**
 * Reads the goal of the trial under the cursor.
 * @return The goal line of the start of its match in capitals, no words for a boss of a run, whose name says it, or nullptr
 *         when the pack lacks the preset of the trial. Valid until the next call.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
const char *G_TrialsGoal(void);

/**
 * Reads the heading of the mission tree.
 * @return "TRIAL OF" and the name of the character of a one player trial, or no words in any other play mode, valid until
 *         the next call.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
const char *G_TrialsHeading(void);

/**
 * Reads one accumulated count of one local player.
 * @param player Local player slot, 0 to BADGES_PLAYERS minus one.
 * @param stat A BADGES_STAT value.
 * @param value Receives the count.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a slot, statistic or destination out of range.
 * @behavior Implemented by the game in code/game/src/FRONTEND/STATS/STATS.c.
 */
int G_BadgesStat(int player, int stat, int *value);

/** Who Player 1 of the pages of HONORS is, and which medals the record of that player holds. */
typedef struct BadgesPlayer {
    char name[COM_PAKNAME_TEXT]; /* in UTF-8, empty for a player with no saved name */
    const char *rank;
    bool medal[BADGES_MEDAL_TOTAL];
} BadgesPlayer;

/**
 * Reads the name, the rank and the medals of Player 1.
 * @param out Receives them.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a missing destination.
 * @behavior Implemented by the game in code/game/src/FRONTEND/STATS/STATS.c.
 */
int G_BadgesPlayer(BadgesPlayer *out);

/**
 * Reads what a medal is given for.
 * @param medal The medal, 0 to BADGES_MEDAL_TOTAL minus one.
 * @return The words, or nullptr for a number that is no medal.
 * @behavior Implemented by the game in code/game/src/FRONTEND/STATS/STATS.c.
 */
const char *G_BadgesMedalName(int medal);

#ifdef __cplusplus
}
#endif

#endif
