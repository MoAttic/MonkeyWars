/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module State shared by character select (select_screens.c, owner 7), weapon select (weapon_select.c, owner 8) and the game side
 * action router.
 */
#ifndef UI_SELECT_STATE_H
#define UI_SELECT_STATE_H

#include <stdbool.h>
#include <stddef.h>

#include "trials/trials_campaign.h"
#include "ui/screens/headcount.h"
#include "ui/mwui_menu.h"
#include "ui/screens/select_category.h"
#include "ui/screens/select_corners.h"
#include "ui/screens/select_ring.h"
#include "ui/screens/select_slots.h"
#include "ui/screens/team_look.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owners of the select slice, as numbered in screens.h. */
enum {
    UI_SELECT_OWNER_CHARACTER = 7,
    UI_SELECT_OWNER_EQUIPMENT = 8,
    UI_SELECT_OWNER_BAG = 20049 /* the items of a Trials run */
};

/** Players a select screen seats, two to a corner. */
constexpr int UI_SELECT_PLAYERS = SELECT_HANDS;
/** Fighters the character screen seats at once: two to a corner. */
constexpr int UI_SELECT_SEATS = SELECT_SET;
/** The levels of a bot, the easiest first. */
constexpr int UI_SELECT_LEVELS = 3;
/** Costumes of a character the rack of a seat has room for. */
constexpr int UI_SELECT_COSTUMES = 3;
/** Equipment columns a player turns: the melee weapon, two of the first kind, two weapons and one of the last kind. */
constexpr int UI_SELECT_EQUIP_COLUMNS = 6;
/** The column of the melee weapon. */
constexpr int UI_SELECT_EQUIP_MELEE = 0;
/** Rows of the rack a player's loadout cursor walks: the equipment columns, then OK. */
constexpr int UI_SELECT_EQUIP_ROWS = UI_SELECT_EQUIP_COLUMNS + 1;
/** Longest text value, with its terminator. */
constexpr size_t UI_SELECT_TEXT = 48;

/** Node ids of the select trees. Ids are unique across the screens so one action handler reads them directly. */
enum {
    UI_SELECT_ID_NONE = 0,
    UI_SELECT_ID_BAG_CELL = 60,          /* + item: its square on the page of the items */
    UI_SELECT_ID_BAG_GO = 80,            /* the strap of that page, which goes back to the map */
    UI_SELECT_ID_BAG_VIEW = 90,          /* + item: the room of its 3D model */
    UI_SELECT_ID_CHARACTER_CELL = 100,   /* + roster row: the portrait of a character that may be chosen */
    UI_SELECT_ID_CHARACTER_RANDOM = 120, /* the question mark */
    UI_SELECT_ID_CHARACTER_VIEW = 130,   /* + seat: the 3D preview box of that seat */
    UI_SELECT_ID_CHARACTER_ROW = 140,    /* + seat: the glass panel of what is chosen for that seat now, which left and right turn */
    UI_SELECT_ID_CHARACTER_TAKE = 150,   /* + seat: its fighter while that panel stands in the middle, where the pointer takes the choice too */
    UI_SELECT_ID_EQUIP_ROW = 200,        /* + UI_SELECT_EQUIP_ROWS * corner + row, see UI_SelectEquipRow */
    UI_SELECT_ID_EQUIP_DEFAULT = 228,    /* + side, 0 left and 1 right: the DEFAULT button on the strap of that console */
    UI_SELECT_ID_EQUIP_VIEW = 230,       /* + corner: the 3D preview box of the character there */
    UI_SELECT_ID_EQUIP_ITEM_VIEW = 240,  /* + corner: the 3D preview box of the item under the cursor there */
    UI_SELECT_ID_EQUIP_ITEM_TURN = 245,  /* + corner: the turning model of that item, a choice for the pointer */
    UI_SELECT_ID_TREE_VIEW = 250,        /* + corner: the same bay on the mission tree */
    UI_SELECT_ID_CAREER_VIEW = 350,      /* + player: the window on the fighter of CAREER STATS, which has one */
    UI_SELECT_ID_RING_PREV = 390,        /* the tab that turns the ring one column back */
    UI_SELECT_ID_RING_NEXT = 391,        /* the tab that turns it one column on */
    UI_SELECT_ID_CATEGORY = 392,         /* + side, 0 left and 1 right: the strap of that console, which turns the category */
    UI_SELECT_ID_PACK_CELL = 400         /* + place in the cast: the portrait of a pack character */
};

static_assert(UI_SELECT_ID_EQUIP_ROW + UI_SELECT_EQUIP_ROWS * SELECT_CORNERS <= UI_SELECT_ID_EQUIP_DEFAULT &&
                  UI_SELECT_ID_EQUIP_DEFAULT + 2 <= UI_SELECT_ID_EQUIP_VIEW,
              "no two ids of the equipment screen are the same");

/**
 * The row id of a slot of the rack in a corner.
 * @param corner The corner, 0 to SELECT_CORNERS - 1.
 * @param row Equipment column, which the row turns, or UI_SELECT_EQUIP_COLUMNS for OK.
 * @return The id.
 */
static inline int UI_SelectEquipRow(int corner, int row) {
    return UI_SELECT_ID_EQUIP_ROW + UI_SELECT_EQUIP_ROWS * corner + row;
}

/**
 * Finds the place of an id in a row of ids.
 * @param id The id.
 * @param first The first id of the row.
 * @param count How many there are.
 * @return The place from 0, or -1 for an id of another row.
 */
static inline int UI_SelectIdPlace(int id, int first, int count) {
    return id >= first && id < first + count ? id - first : -1;
}

/** The Trial chosen from the list. All zeros is the campaign of the cartridge, and a count nobody chose yet stands for one player. */
typedef struct UI_SelectTrial {
    TrialsCampaign campaign;
    Headcount count; /* a bot, when there is one, plays Player 2 */
} UI_SelectTrial;

/** The kinds of items the bag of a Trials run holds. */
constexpr int UI_SELECT_BAG_ITEMS = 7;

/** One item of the bag. */
typedef struct UI_SelectItem {
    const char *name;
    int held, brought; /* how many there are, and how many of them the next match uses */
    bool usable;       /* one more can be used now */
} UI_SelectItem;

/** The bag of a Trials run and the item under the cursor. */
typedef struct UI_SelectBag {
    UI_SelectItem item[UI_SELECT_BAG_ITEMS];
    int cursor;
} UI_SelectBag;

/** The seat of Player 2. */
constexpr int UI_SELECT_SECOND = 1;

/** One fighter of the character screen: a player, or a bot somebody chooses for. */
typedef struct UI_SelectSeat {
    bool seated;
    bool choosing;
    bool idle;    /* it is not ready and nobody chooses for it yet, so its bay is empty and it shows no cursor */
    int number;   /* its place in the match, from 1 */
    SelectStep step; /* what is chosen for it now */
    int team;     /* its team, or the one its cursor stands on, where the match plays in teams */
    bool leveled; /* a bot of a match, which plays on a level */
    int level;    /* that level, 0 to UI_SELECT_LEVELS - 1 */
    int cell;     /* roster row of the character, or UI_SELECT_ROSTER plus the place of a pack character in the cast */
    int costume;  /* 0 to costumes - 1 */
    int costumes; /* 1 to UI_SELECT_COSTUMES */
    char name[40]; /* the name of the character, or RANDOM on the question mark */
} UI_SelectSeat;

/** One player of the equipment screen. */
typedef struct UI_SelectLoadout {
    bool seated;
    bool choosing;
    bool fixed;                          /* the character keeps its own weapons and has no item to turn */
    bool packed;                         /* the weapons stand from the top slot down with no gap, else each in the slot of its column */
    bool spare[UI_SELECT_EQUIP_COLUMNS]; /* of a packed rack: an empty column an owned weapon could fill, which stands under the weapons */
    int column;                          /* the column under the cursor, UI_SELECT_EQUIP_COLUMNS for OK */
    int badge[UI_SELECT_EQUIP_COLUMNS];  /* the badge of each item (weapon_icon.h), -1 for a free slot */
    char item[UI_SELECT_TEXT];           /* the name of the item under the cursor, empty on OK */
} UI_SelectLoadout;

/** Where the ring of the character screen stands. The page of a new visit starts from all zeros. */
typedef struct UI_SelectRing {
    int turn;                    /* the ring column in the left column of the grid */
    int seen[UI_SELECT_SEATS];   /* the id each seat's cursor stood on when the ring last followed it, 0 for none yet */
    int column[UI_SELECT_SEATS]; /* the ring column that id had then */
} UI_SelectRing;

/** Where the fighters of the Trials, of a paused match and of its options stand. */
typedef enum UI_SelectBays {
    UI_SELECT_BAYS_RACKED, /* in the upper bay, beside a rack */
    UI_SELECT_BAYS_WIDE,   /* one who has no rack fills the upper window of the steel */
    UI_SELECT_BAYS_SHARED, /* two share that window */
    UI_SELECT_BAYS_MATCHUP /* in the four windows of two consoles that face each other, by corner (trial_matchup.h) */
} UI_SelectBays;

/**
 * What the game side fills and the select trees read.
 * @invariant Every string is NUL terminated. An empty string is a real answer, an unknown key is not.
 */
typedef struct UI_SelectState {
    SelectCategory category;     /* whose portraits the character screen shows. The game side keeps it */
    bool category_straps;        /* the straps of the character screen show the category. Off, so its steel is unbroken */
    bool open[UI_SELECT_ROSTER]; /* the characters the profiles unlocked, of the category */
    UI_SelectSeat seat[UI_SELECT_SEATS];
    int drives[UI_SELECT_PLAYERS]; /* the seat of the character screen the input of each player moves, SELECT_NOBODY for none */
    /* Where the cursor of each seat stands on the character screen when it is not on the character of that seat:
     * UI_SELECT_ID_CHARACTER_RANDOM, else UI_SELECT_ID_NONE. The game side keeps it. */
    int cursor[UI_SELECT_SEATS];
    UI_SelectLoadout loadout[UI_SELECT_PLAYERS];
    int teams;                                 /* the teams to choose from, 0 for a match without them */
    int packs;                                 /* pack characters of the cast */
    bool (*pack_hidden)(int place);            /* tells whether a pack character is not on show, which takes no square */
    bool (*pack_shut)(int place);              /* tells whether a pack character is shown faded and may not be chosen, nullptr
                                                  where none is */
    int named;                                 /* the pack character the last cursor move chose, -1 for none */
    char named_title[40];                      /* its title */
    UI_SelectRing ring;
    /* The seats whose bay waits for the look of a pack character, on the character and the equipment screen. */
    bool waiting[UI_SELECT_SEATS];
    bool second_is_bot; /* a bot plays Player 2 of a Trial, so the first player chooses its weapons after the own ones */
    UI_SelectTrial trial;
    UI_SelectBag bag;
    bool narrow_bays; /* the fighter bays of the mission tree or of the options console keep one width in every window */
    UI_SelectBays bays; /* and where they stand */
    MwuiCells career_bay; /* the window on the fighter of CAREER STATS as the page was last built, in cells */
    bool career_waits;    /* its fighter still loads, so the window shows none */
} UI_SelectState;

/**
 * The one select state both sides share.
 * @return The state, never null.
 */
UI_SelectState *UI_SelectStateGet(void);

/**
 * Finds how a seat of the character screen stands in its corner.
 * @param state The state.
 * @param seat The seat, 0 to UI_SELECT_SEATS - 1.
 * @return Its place, SELECT_PLACE_NONE while the other seat of the corner is on show or its turn has not come.
 */
static inline SelectPlace UI_SelectSeatPlace(const UI_SelectState *state, int seat) {
    SelectPair pair[2];
    SelectPlace places[2];
    for (int i = 0; i < 2; i++) {
        const UI_SelectSeat *of = &state->seat[seat % SELECT_CORNERS + SELECT_CORNERS * i];
        pair[i] = (SelectPair){.seated = of->seated, .ready = of->seated && !of->choosing, .chosen = of->choosing && !of->idle};
    }
    SelectCorner_Places(pair, places);
    return places[seat / SELECT_CORNERS];
}

/**
 * Tells whether a fighter of the character screen has a window now: one somebody chooses for or who is ready, unless the other one of its
 * corner has the whole bay. A window on its way in or out counts.
 * @param seat The seat, 0 to UI_SELECT_SEATS - 1.
 * @return True for a seat whose 3D box has a width.
 */
bool UI_SelectSeatOnShow(int seat);

/**
 * Finds whose turn it is on the equipment screen. The players choose one after another, the lowest one who still chooses first.
 * @param state The state.
 * @return The player, or SELECT_NOBODY once every seated player confirmed.
 */
static inline int UI_SelectTurn(const UI_SelectState *state) {
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        if (state->loadout[player].seated && state->loadout[player].choosing) {
            return player;
        }
    }
    return SELECT_NOBODY;
}

/**
 * Finds the player whose rack a corner of the equipment screen shows.
 * @param state The state.
 * @param corner The corner, 0 to SELECT_CORNERS - 1.
 * @return The player.
 */
static inline int UI_SelectRackPlayer(const UI_SelectState *state, int corner) {
    const UI_SelectLoadout *second = &state->loadout[corner + SELECT_CORNERS];
    const bool due = !second->choosing || UI_SelectTurn(state) == corner + SELECT_CORNERS;
    const bool shown = second->seated && due;
    return SelectCorner_Rack(corner, state->loadout[corner].choosing, shown);
}

/**
 * Moves the fighter bays, the ring and the glass panels by a time once the doors of their menu have shut, and builds the menu again while
 * they move.
 * @param seconds Length of the step.
 * @return MOTECH_OK, or the refusal of the refresh.
 */
int UI_SelectStep(double seconds);

/**
 * Copies the game state a select screen shows. The game side defines it and every build of a select tree calls it, so a tree
 * never shows a value of the visit before.
 * @param owner UI_SELECT_OWNER_CHARACTER, UI_SELECT_OWNER_EQUIPMENT or UI_SELECT_OWNER_BAG.
 * @param state Receives the part of the state that screen reads.
 */
void G_SelectSnapshot(int owner, UI_SelectState *state);

/**
 * Answers where a 3D box of a select screen lies, by the view the page takes the box from (bay_view.h).
 * @param node_id UI_SELECT_ID_CHARACTER_VIEW, UI_SELECT_ID_EQUIP_VIEW, UI_SELECT_ID_EQUIP_ITEM_VIEW,
 *        UI_SELECT_ID_TREE_VIEW or UI_SELECT_ID_CAREER_VIEW plus a corner, and for the first one plus a seat.
 * @param target_w Width of the render target in pixels.
 * @param target_h Height of the render target in pixels.
 * @param out Receives the node rectangle in target pixels.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id that is no 3D box, or MOTECH_ERR_INVALID.
 */
int UI_SelectViewportRect(int node_id, float target_w, float target_h, MwuiRect *out);

/**
 * Finds the square of an item on the page of the items, in cells of the menu grid.
 * @param item The item, 0 to UI_SELECT_BAG_ITEMS minus one.
 * @return Its box.
 */
MwuiCells UI_SelectBagCells(int item);

/**
 * Answers where the picture of the camera of the 3D items of equipment select lies: 4:3, as tall as the page and in its
 * middle, so an item keeps its shape and stands in its box at every window shape.
 * @param target_w Width of the render target in pixels.
 * @param target_h Height of the render target in pixels.
 * @param out Receives the picture's rectangle in target pixels.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
int UI_SelectItemPicture(float target_w, float target_h, MwuiRect *out);

#ifdef __cplusplus
}
#endif

#endif
