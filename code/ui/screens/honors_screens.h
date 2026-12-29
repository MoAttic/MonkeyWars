/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module HONORS: the glass hub (20053), AWARDS (20054) and the CAREER CONSOLE (20055). The fourth page, N64 MEDALS, is the page of
 * the cartridge (trials_screens.h, owner 16).
 *
 * The pages read the player through the seam of the cartridge's page and every other award through HonorsAwards, and write nothing.
 * What stands where is in badge_grid.h and award_slots.h, what the drawer of the CAREER CONSOLE says is in honors_drawer.c, and the
 * look of the pages is in honors_screens.c, so each changes without the others.
 */
#ifndef UI_SCREENS_HONORS_SCREENS_H
#define UI_SCREENS_HONORS_SCREENS_H

#include <stdint.h>

#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"
#include "ui/screens/award_slots.h"
#include "ui/screens/badge_grid.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner ids from screens.h that this slice registers. */
enum { HONORS_OWNER_HUB = 20053, HONORS_OWNER_AWARDS = 20054, HONORS_OWNER_CAREER = 20055 };

/** Node ids. */
enum {
    HONORS_ID_AWARDS = 1, /* the rows of the hub */
    HONORS_ID_CAREER = 2,
    HONORS_ID_MEDALS = 3,
    HONORS_ID_BACK = 4,
    HONORS_ID_STRAP = 5, /* what the options input presses: the next player on AWARDS, the career numbers on the CAREER CONSOLE */
    HONORS_ID_LEFT = 6,  /* the ways off a badge */
    HONORS_ID_RIGHT = 7,
    HONORS_ID_UP = 8,
    HONORS_ID_DOWN = 9,
    HONORS_ID_PREV_PAGE = 10, /* the arrows beside a grid that scrolls */
    HONORS_ID_NEXT_PAGE = 11,
    HONORS_ID_DRAWER = 12, /* the strap of the drawer, which shuts it */
    HONORS_ID_ITEM_FIRST = 1000
};

/** The items of the grids: the medals from 0, then the awards in the order of HonorsAwards. All minigame icons share one item, since
 * the profile counts them and does not say which ones they are. */
constexpr int HONORS_ITEM_AWARD = AWARD_SLOTS_MEDALS;
constexpr int HONORS_ITEM_ICONS = INT16_MAX;

/** Room for the words of an award. */
enum { HONORS_NAME_BYTES = 48, HONORS_GOAL_BYTES = 96, HONORS_KEY_BYTES = 24 };

/** One award that is no medal of the cartridge. */
typedef struct HonorsAward {
    char name[HONORS_NAME_BYTES];
    char goal[HONORS_GOAL_BYTES];
    char owner[HONORS_NAME_BYTES];  /* the game or mod it belongs to */
    char picture[HONORS_KEY_BYTES]; /* the image key of its flat badge */
    bool held;
    int64_t when; /* when it was earned, 0 while it is not */
} HonorsAward;

/** Where the awards come from. */
typedef struct HonorsAwards {
    int (*count)(void);
    /** Reads an award of a player, 0 to 3. False for one that is not there. */
    bool (*read)(int player, int index, HonorsAward *out);
} HonorsAwards;

/**
 * Says where the awards come from.
 * @param awards The calls, which are copied, or nullptr for a program with the medals of the cartridge alone.
 */
void Honors_SetAwards(const HonorsAwards *awards);

/** Registers the three screens. */
void UI_ScreensHonors(void);

/** What a page leaves to the program. */
typedef enum HonorsWish {
    HONORS_WISH_NONE,
    HONORS_WISH_LEAVE,      /* close the page */
    HONORS_WISH_NEXT_PLAYER /* show the next player, then Honors_Enter */
} HonorsWish;

/**
 * Handles an action of AWARDS or the CAREER CONSOLE: the cursor, the pages of the grid and the drawer.
 * @param owner The page.
 * @param action The action.
 * @param wish Receives what is left to the program.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing argument, MOTECH_ERR_NOT_FOUND for another owner or a row the page has not, or
 *         the status of the page.
 */
int Honors_Action(int owner, const MwuiAction *action, HonorsWish *wish);

/** Puts a page at its start: no drawer, and the cursor on the badge the page opens with. Call it before the page opens. */
void Honors_Enter(int owner);

/**
 * Moves the slide of the grid, the bay and the drawer.
 * @param seconds Length of the step.
 * @return MOTECH_OK or the status of the page.
 */
int Honors_Step(double seconds);

/** The model a page shows. */
typedef struct HonorsModel {
    int item;         /* a medal, an award or HONORS_ITEM_ICONS */
    MwuiRect picture; /* the box the picture of the menu camera covers edge for edge, in target pixels */
} HonorsModel;

/** A point of the menu grid. */
typedef struct HonorsPoint {
    float x, y;
} HonorsPoint;

/** Where the camera of the menus sees the medal of the cartridge: in the middle of the lower bay. The plate of an award stands in
 * the same place. */
constexpr HonorsPoint HONORS_STAND_MEDAL = {50.4f, 162.9f};
/** Where it sees the middle of the minigame icon: the reward of a trial is in the middle of its page, and the emblem stands over its
 * own origin. */
constexpr HonorsPoint HONORS_STAND_ICONS = {142.0f, 84.0f};

/**
 * Places a model in a bay at the left side of a page. The camera shows its picture over the menu grid, and the box moves that
 * picture so that the point where the model stands lands in the bay.
 * @param target_w The width of the target.
 * @param target_h The height of the target.
 * @param widen How the page widens.
 * @param stand Where the model stands.
 * @param bay The middle of the bay.
 * @param closer How many times larger the model is than the cartridge draws it.
 * @return The box.
 */
MwuiRect Honors_BayPicture(float target_w, float target_h, const MwuiWiden *widen, HonorsPoint stand, HonorsPoint bay, float closer);

/**
 * Names the model of AWARDS or the CAREER CONSOLE.
 * @param owner The page.
 * @param target_w The width of the target.
 * @param target_h The height of the target.
 * @param out Receives it.
 * @return False for another page, a target with no pixels and a place with nothing earned on it.
 */
bool Honors_Model(int owner, float target_w, float target_h, HonorsModel *out);

#ifdef __cplusplus
}
#endif

#endif
