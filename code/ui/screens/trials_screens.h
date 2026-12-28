/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Node ids and the game side reads shared by the trials screens and G_MenuTrialsAction.
 *
 * The mission tree (10, and 15 after the loadouts of two players), Badges (16), Trials submenu (20020), Trials controller
 * notice (20021) and Trials options (20047) are UI_Scene trees. The game answers their actions in
 * code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
#ifndef TRIALS_SCREENS_H
#define TRIALS_SCREENS_H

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
    TRIALS_OWNER_MENU = 20047 /* the options the strap of the mission tree opens */
};

/** Owner id of the cartridge's Badges screen, the page Player Stats opens. */
constexpr int BADGES_OWNER = 16;

/** The counts the Badges screen reads for one player. */
enum { BADGES_STAT_KILLS, BADGES_STAT_DEATHS, BADGES_STAT_WINS, BADGES_STAT_MEDALS, BADGES_STAT_ICONS };

/** The players the Badges screen steps through, and what the cartridge counts medals and icons out of. */
constexpr int BADGES_PLAYERS = 4;
constexpr int BADGES_MEDAL_TOTAL = 50;
constexpr int BADGES_ICON_TOTAL = 36;

/** Screens the trials screens hand over to. Their trees belong to other slices. */
enum {
    TRIALS_NEXT_MAIN = 3,
    TRIALS_NEXT_CHARACTER = 7,
    TRIALS_NEXT_MATCH_START = 25,
    TRIALS_NEXT_PAK_PROFILE = 19,
    TRIALS_NEXT_OPTIONS = 20001 /* the Options page, whose rows the Trials options repeat */
};

/** The trials of the game, all of them stages of the mission tree. */
constexpr int TRIALS_LEVEL_COUNT = 36;

/** The seats a trial is played from, and the items of a loadout the console shows. */
constexpr int TRIALS_FIGHTERS = 2;
constexpr int TRIALS_BADGES = 5;

/** Node ids. The stages of the mission tree count up from TRIALS_ID_LEVEL_FIRST, the medals from BADGES_ID_MEDAL_FIRST. */
enum {
    TRIALS_ID_BACK = 1,
    TRIALS_ID_ONE_PLAYER = 2,
    TRIALS_ID_TWO_PLAYER = 3,
    TRIALS_ID_OK = 4,
    BADGES_ID_PLAYER = 5,
    TRIALS_ID_VIEW_UPPER = 6, /* the upper bay: the fighter of the first player */
    TRIALS_ID_VIEW_LOWER = 7, /* the lower bay: the arena, or the fighter of the second player */
    TRIALS_ID_OPTIONS = 8,    /* the button on the strap, which opens the options over the tree */
    TRIALS_ID_SAVE = 9,       /* Trials options: write the players back to their Controller Paks */
    TRIALS_ID_PAK = 10,       /* Trials options: the Controller Pak pages */
    TRIALS_ID_OPTION_FIRST = 20, /* Trials options: plus the place of a row in the table of the Options page */
    TRIALS_ID_LEVEL_FIRST = 100,
    BADGES_ID_MEDAL_FIRST = 200
};

/** How a stage stands on the mission tree, dimmest first. */
typedef enum TrialStage {
    TRIAL_STAGE_HIDDEN = 0, /* the character never meets it: it is not drawn */
    TRIAL_STAGE_SHUT,       /* drawn and not open yet */
    TRIAL_STAGE_PENDING,    /* open and not finished */
    TRIAL_STAGE_FINISHED
} TrialStage;

/** The stages the four directions lead to, negative for none. */
typedef struct TrialNeighbours {
    int right, left, up, down;
} TrialNeighbours;

/** The loadout of a fighter as the archive pictures of its items. */
typedef struct TrialLoadout {
    int badge[TRIALS_BADGES];
    int badges;
} TrialLoadout;

/** The most stages a map shows: the 36 of the mission tree, or the 42 cells of a page of a Trials run. */
constexpr int TRIALS_STAGES_MOST = 42;

/** The words of a line about the room under the cursor. */
constexpr int TRIALS_CLIMB_WORDS = 48;

/** What the map shows of a Trials run beside its rooms. */
typedef struct TrialsClimb {
    bool on;                             /* a run is in play. Every other member is read only then */
    int floor, lives;
    int64_t score;
    int weapon[6];                       /* for each slot an archive picture or a CONSOLE_PICTURE value (console_frame.h) */
    int lifeline[2];                     /* the same for each lifeline */
    bool usable[2];                      /* the lifeline works on the map, so its button is shown beside the rack */
    char detail[TRIALS_CLIMB_WORDS];     /* the mode and the bots of the room, or its boss */
    char reward[TRIALS_CLIMB_WORDS];
} TrialsClimb;

struct TrialTreeShape;

/** What the mission tree shows. */
typedef struct TrialsCatalog {
    const struct TrialTreeShape *shape;  /* the pictures of a page of a run, or nullptr for the mission tree */
    TrialStage stage[TRIALS_STAGES_MOST];
    TrialNeighbours next[TRIALS_STAGES_MOST];
    int focus;                            /* the trial the cursor starts on, always an open one */
    int fighters;                         /* 1 with the arena in the lower bay, 2 with a fighter in each */
    TrialLoadout loadout[TRIALS_FIGHTERS];
    TrialsClimb climb;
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
 * Reads the heading of the mission tree.
 * @return "TRIAL OF" and the name of the character of a one player trial, or no words in any other play mode, valid until
 *         the next call.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
const char *G_TrialsHeading(void);

/** How the trials are saved, as the Trials options tell it. */
typedef struct TrialsSaving {
    bool can_save;    /* a player of the trial came from a Controller Pak, so there is a pak to write to */
    const char *line; /* what becomes of the progress, or how the save the player just asked for went */
} TrialsSaving;

/**
 * Reads how the trials are saved.
 * @return Whether SAVE GAME can be pressed and the line over it, whose words are never nullptr.
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
TrialsSaving G_TrialsSaving(void);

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
 * @param stat A BADGES_STAT value.
 * @param value Receives the count.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a slot, statistic or destination out of range.
 * @behavior Implemented by the game in code/game/src/FRONTEND/STATS/STATS.c.
 */
int G_BadgesStat(int player, int stat, int *value);

/** Who a player of the Badges screen is and which medals that player holds. */
typedef struct BadgesPlayer {
    char name[9];
    const char *rank;
    bool medal[BADGES_MEDAL_TOTAL];
} BadgesPlayer;

/**
 * Reads the name, the rank and the medals of one local player.
 * @param player Local player slot, 0 to BADGES_PLAYERS minus one.
 * @param out Receives them.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a slot or destination out of range.
 * @behavior Implemented by the game in code/game/src/FRONTEND/STATS/STATS.c.
 */
int G_BadgesPlayer(int player, BadgesPlayer *out);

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
