/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module HONORS: the glass hub (20053), PLAYER AWARDS (20054) and CAREER STATS (20055).
 *
 * Both pages show Player 1 alone. They read the name and the rank through the seam in trials_screens.h, and the medals, every other
 * award and the career counters through HonorsSource. PLAYER AWARDS opens with the medals of the cartridge. Its strap slides the
 * other awards in and out, and the setting ui_awardsExpanded keeps that choice. What stands where is in badge_grid.h and
 * award_slots.h, when the badges turn is in award_turn.h, and the rows of CAREER STATS are in honors_career.c.
 */
#ifndef UI_SCREENS_HONORS_SCREENS_H
#define UI_SCREENS_HONORS_SCREENS_H

#include <stdint.h>

#include "motech/cvar.h"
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
    HONORS_ID_BACK = 3,
    HONORS_ID_STRAP = 4, /* what the options input presses on PLAYER AWARDS: the awards slide in or out */
    HONORS_ID_LEFT = 5,  /* the ways off a badge */
    HONORS_ID_RIGHT = 6,
    HONORS_ID_UP = 7,
    HONORS_ID_DOWN = 8,
    HONORS_ID_PREV_PAGE = 9, /* the arrows beside a grid that scrolls */
    HONORS_ID_NEXT_PAGE = 10,
    HONORS_ID_VIEW = 11, /* the window on the fighter of CAREER STATS */
    HONORS_ID_ITEM_FIRST = 1000
};

/** The items of the grid: the medals from 0, then the awards in the order of HonorsSource. */
constexpr int HONORS_ITEM_AWARD = AWARD_SLOTS_MEDALS;
/** The most items of the grid. */
constexpr int HONORS_ITEMS_MOST = AWARD_SLOTS_MEDALS + AWARD_SLOTS_AWARDS;

/** Room for the words of an award. */
enum { HONORS_NAME_BYTES = 48, HONORS_GOAL_BYTES = 96, HONORS_KEY_BYTES = 24, HONORS_DAY_BYTES = 8 };

/** The picture of the light behind a new award. */
#define HONORS_GLOW_KEY "award/glow"
/** The setting that keeps the awards of the port in view: 0 for the medals of the cartridge alone. */
#define HONORS_EXPANDED_CVAR "ui_awardsExpanded"

/** When something was earned. */
typedef struct HonorsWhen {
    int64_t at;                 /* seconds since 1970 UTC, 0 for one with no time */
    char day[HONORS_DAY_BYTES]; /* "DEC 12", empty with no time */
} HonorsWhen;

/** One award that is no medal of the cartridge. */
typedef struct HonorsAward {
    char name[HONORS_NAME_BYTES];
    char goal[HONORS_GOAL_BYTES];
    char owner[HONORS_NAME_BYTES];  /* the game or mod it belongs to */
    char picture[HONORS_KEY_BYTES]; /* the image key of its flat badge */
    char locked[HONORS_KEY_BYTES];  /* that of the same badge in dark steel, for one that is not earned */
    char count[HONORS_NAME_BYTES];  /* how far the player is, such as "12 OF 36 ICONS", empty for an award that shows none */
    bool held;
    HonorsWhen when;
} HonorsAward;

/** Whether a medal of the cartridge is earned, and when that was. */
typedef struct HonorsMedal {
    bool held;
    HonorsWhen when;
} HonorsMedal;

/** The career counters of Player 1, all of them from the local profile. */
typedef struct HonorsCareer {
    uint32_t matches, wins;
    uint32_t kills, deaths;   /* the frags of each match, at least 0, and the falls to other players */
    uint32_t killed, gibbed; /* enemies in every game, Trial and mod */
    uint32_t snipes, monkeys, chickens, suicides;
    uint32_t streak; /* the longest one */
    uint32_t shots, hits;
    int fighter;              /* the number of the most played fighter, or the default one before the first match */
    uint32_t fighter_matches; /* the matches with that fighter */
    char fighter_name[HONORS_NAME_BYTES];
} HonorsCareer;

/** Where the pages read the badges and the counters of Player 1. */
typedef struct HonorsSource {
    int (*count)(void); /* the awards */
    /** Reads an award. False for one that is not there. */
    bool (*read)(int index, HonorsAward *out);
    /** Reads a medal of the cartridge. */
    HonorsMedal (*medal)(int medal);
    /** Notes that PLAYER AWARDS opens and tells when that was the last time, 0 for never. */
    int64_t (*visit)(void);
    /** Reads the career counters. */
    void (*career)(HonorsCareer *out);
} HonorsSource;

/**
 * Says where the awards and the counters come from.
 * @param source The calls, which are copied, or nullptr for a program with the medals of the cartridge alone.
 */
void Honors_SetSource(const HonorsSource *source);

/**
 * Binds the settings that hold HONORS_EXPANDED_CVAR.
 * @param cvars The registry, which outlives the binding, or nullptr to let it go.
 */
void Honors_Bind(MoTechCvarRegistry *cvars);

/** Registers the three screens. */
void UI_ScreensHonors(void);

/** What a page leaves to the program. */
typedef enum HonorsWish {
    HONORS_WISH_NONE,
    HONORS_WISH_LEAVE /* close the page */
} HonorsWish;

/**
 * Handles an action of PLAYER AWARDS or CAREER STATS.
 * @param owner The page.
 * @param action The action.
 * @param wish Receives what is left to the program.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing argument, MOTECH_ERR_NOT_FOUND for another owner or a row the page has not,
 *         MOTECH_ERR_CONTRACT for a strap with no settings bound, or the status of the page or the setting.
 */
int Honors_Action(int owner, const MwuiAction *action, HonorsWish *wish);

/** Puts a page at its start. On PLAYER AWARDS this ends the visit before, so what was new then is new no more. Call it before the page
 * opens. */
void Honors_Enter(int owner);

/**
 * Moves the grid, the slide of its awards and the turn of its badges, and follows the loading of the fighter.
 * @param seconds Length of the step.
 * @return MOTECH_OK or the status of the page.
 */
int Honors_Step(double seconds);

/** The fighter in the window of CAREER STATS, by number. */
int Honors_Fighter(void);

/** The badge PLAYER AWARDS turns in its upper bay. */
typedef struct HonorsModel {
    int item;         /* a medal or an award */
    const char *coin; /* the image key of the picture of a map medal, which is a coin, nullptr for any other item */
    MwuiRect picture; /* the box the picture of the menu camera covers edge for edge, in target pixels */
} HonorsModel;

/** A point of the menu grid. */
typedef struct HonorsPoint {
    float x, y;
} HonorsPoint;

/** Where the camera of the menus sees the medal of the cartridge. A coin stands in the same place. */
constexpr HonorsPoint HONORS_STAND_MEDAL = {50.4f, 162.9f};

/**
 * Places a model on a page. The camera shows its picture over the menu grid, and the box moves that
 * picture so that the point where the model stands lands where the page wants it.
 * @param target_w The width of the target.
 * @param target_h The height of the target.
 * @param widen How the page widens.
 * @param stand Where the model stands.
 * @param at The point of the page it lands on.
 * @param closer How many times larger the model is than the cartridge draws it.
 * @param hold The side of the page that point keeps to.
 * @return The box.
 */
MwuiRect Honors_Picture(float target_w, float target_h, const MwuiWiden *widen, HonorsPoint stand, HonorsPoint at, float closer,
                        MwuiHold hold);

/**
 * Names the model of PLAYER AWARDS, where it stands once the doors of the page have shut.
 * @param owner The page that is drawn.
 * @param target_w The width of the target.
 * @param target_h The height of the target.
 * @param out Receives it.
 * @return False for another page, a target with no pixels and a place with nothing earned on it.
 */
bool Honors_Model(int owner, float target_w, float target_h, HonorsModel *out);

/** What a badge shows on both sides of its coin. */
typedef struct HonorsFace {
    const char *medal; /* the image key of the medal or of its empty socket, nullptr for an award */
    bool held;         /* it is earned */
} HonorsFace;

/**
 * Reads the face of an item, in or out of view.
 * @param item The item.
 * @param out Receives it.
 * @return False past the last item.
 */
bool Honors_Face(int item, HonorsFace *out);

/** One badge of the grid that turns now. The page leaves its flat picture out, and the game draws its coin there. */
typedef struct HonorsCoin {
    int item;
    float angle;      /* degrees about its upright axis */
    MwuiRect picture; /* the box the picture of the menu camera covers edge for edge, in target pixels */
} HonorsCoin;

/**
 * Names a badge that turns. One that stands under the steel at a side of the glass, whole or in part, stays flat.
 * @param owner The page that is drawn.
 * @param target_w The width of the target.
 * @param target_h The height of the target.
 * @param index Counts them, from 0.
 * @param out Receives it.
 * @return False past the last one, for another page and for a target with no pixels.
 */
bool Honors_Coin(int owner, float target_w, float target_h, int index, HonorsCoin *out);

#ifdef __cplusplus
}
#endif

#endif
