/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Node ids and the game side reads shared by the trials screens and G_MenuTrialsAction.
 *
 * The mission tree or the map of a run (10, and 15 after the loadouts of two players), Badges (16), the list of the Trials
 * (20020), the Trials notice (20021) and the quit question of the tree (20047) are UI_Scene trees. The game answers their actions in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c.
 */
#ifndef TRIALS_SCREENS_H
#define TRIALS_SCREENS_H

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
    TRIALS_OWNER_QUIT = 20047
};

/** Owner id of the cartridge's Badges screen, which HONORS opens as N64 MEDALS. */
constexpr int BADGES_OWNER = 16;

/** The counts the Badges screen reads for one player. */
enum { BADGES_STAT_KILLS, BADGES_STAT_DEATHS, BADGES_STAT_WINS, BADGES_STAT_MEDALS, BADGES_STAT_ICONS };

/** The players the Badges screen steps through, and what the cartridge counts medals and icons out of. */
constexpr int BADGES_PLAYERS = COM_SEAT_LOCAL_MAX;
constexpr int BADGES_MEDAL_TOTAL = 50;
constexpr int BADGES_ICON_TOTAL = 36;

/** Screens the trials screens hand over to. Their trees belong to other slices. */
enum {
    TRIALS_NEXT_MAIN = 3,
    TRIALS_NEXT_CHARACTER = 7,
    TRIALS_NEXT_MATCH_START = 25,
    TRIALS_NEXT_OPTIONS = 20001 /* the Options page, which the strap of the mission tree opens */
};

/** The trials of the game, all of them stages of the mission tree. */
constexpr int TRIALS_LEVEL_COUNT = 36;

/** The seats a trial is played from, and the items of a loadout the console shows. */
constexpr int TRIALS_FIGHTERS = 2;

/** Node ids. The stages of the mission tree count up from TRIALS_ID_LEVEL_FIRST, the medals from BADGES_ID_MEDAL_FIRST. */
enum {
    TRIALS_ID_BACK = 1,
    TRIALS_ID_OK = 4,
    BADGES_ID_PLAYER = 5,
    TRIALS_ID_VIEW_UPPER = 6, /* the upper bay: the fighter of the first player */
    TRIALS_ID_VIEW_LOWER = 7, /* the lower bay: the arena, or the fighter of the second player */
    TRIALS_ID_OPTIONS = 8,    /* the button on the strap or on the steel bar of a run, which opens the options over the tree */
    TRIALS_ID_YES = 9,        /* leaves the tree for the main menu */
    TRIALS_ID_NO = 10,        /* stays on the tree */
    TRIALS_ID_VIEW_BAR = 11,  /* the window on the arena in the bar of two fighters */
    TRIALS_ID_LOADOUT = 12,   /* on the steel bar of a run: opens the weapon chooser over the map */
    TRIALS_ID_ITEMS = 13,     /* on the steel bar of a run: opens the items over the map */
    TRIALS_ID_LEVEL_FIRST = 100,
    BADGES_ID_MEDAL_FIRST = 200,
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
 * @behavior Implemented by the game in code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c, as the two below.
 */
int G_TrialsList(TrialsList *list);

/** Names an entry of the list in capitals, nullptr past its end. */
const char *G_TrialsListTitle(int place);

/** Reads the words of the notice, which says that Player 2 has no controller. */
TrialsNotice G_TrialsNotice(void);

/** How a stage stands on the mission tree, dimmest first. */
typedef enum TrialStage {
    TRIAL_STAGE_HIDDEN = 0, /* the character never meets it, or the fog of a run lies over it: it is not drawn */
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
    int fighters;                         /* 1 with the arena in the lower bay, 2 with a fighter in each and the arena in a bar */
    ConsoleLoadout loadout[TRIALS_FIGHTERS];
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

/** Shows the next of the players of the Badges screen, after the last one the first. */
void G_BadgesNext(void);

/* ---- what the pages of HONORS take over from the page ---- */

/** The left console and the narrow bar of the page: the steel, the glass of the bays, and the words of the upper bay and the strap. */
constexpr int UI_BADGES_LEFT_PAGES = 3;

/**
 * Gives the left console and the narrow bar of the page.
 * @param pages Receives UI_BADGES_LEFT_PAGES pages held to their sides. The words are those of UI_BadgesWords.
 * @return UI_BADGES_LEFT_PAGES.
 */
int UI_BadgesLeft(MwuiNode pages[UI_BADGES_LEFT_PAGES]);

/**
 * Gives the words of a key of the page.
 * @param key The key.
 * @return The words, or nullptr for a key the page has not or a read the game refuses.
 */
const char *UI_BadgesWords(const char *key);

/** Names the picture of a medal in the menu archive, nullptr for a number that is no medal. */
const char *UI_BadgesPicture(int medal);

/**
 * Finds the medal that turns in the lower bay of the page.
 * @param target_w The width of the target.
 * @param target_h The height of the target.
 * @param medal Receives the medal under the cursor.
 * @param picture Receives the box the picture of the menu camera covers, in target pixels.
 * @return False for a target with no pixels and for a medal that is not earned, whose bay keeps its four dots.
 */
bool UI_BadgesModel(float target_w, float target_h, int *medal, MwuiRect *picture);

#ifdef __cplusplus
}
#endif

#endif
