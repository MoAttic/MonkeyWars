/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module State shared by the character, equipment and join screens (owners 7, 8 and 12) and the game side action router.
 */
#ifndef UI_SELECT_STATE_H
#define UI_SELECT_STATE_H

#include <stdbool.h>
#include <stddef.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owners of the select slice, as numbered in screens.h. */
enum {
    UI_SELECT_OWNER_CHARACTER = 7,
    UI_SELECT_OWNER_EQUIPMENT = 8,
    UI_SELECT_OWNER_JOIN = 12
};

/** Players a select screen seats. */
constexpr int UI_SELECT_PLAYERS = 4;
/** Characters of the portrait grid, in roster order. */
constexpr int UI_SELECT_ROSTER = 17;
/** Costumes of a character the rack of a seat has room for. */
constexpr int UI_SELECT_COSTUMES = 3;
/** Equipment columns a player turns: two of the first kind, two weapons and one of the last kind. */
constexpr int UI_SELECT_EQUIP_COLUMNS = 5;
/** Longest text value, with its terminator. */
constexpr size_t UI_SELECT_TEXT = 48;

/** Node ids of the select trees. Ids are unique across the three screens so one action handler reads them directly. */
enum {
    UI_SELECT_ID_NONE = 0,
    UI_SELECT_ID_CHARACTER_CELL = 100,   /* + roster row: the portrait of a character that may be chosen */
    UI_SELECT_ID_CHARACTER_RANDOM = 120, /* the question mark */
    UI_SELECT_ID_CHARACTER_COSTUME = 121, /* the strap: turns the costume of the player who chooses */
    UI_SELECT_ID_CHARACTER_VIEW = 130,   /* + player: the 3D preview box of that player */
    UI_SELECT_ID_EQUIP_CHOICE = 200,     /* + column: turns the item of that column */
    UI_SELECT_ID_EQUIP_CONFIRM = 210,
    UI_SELECT_ID_EQUIP_VIEW = 220,       /* + player: the 3D preview box of that player's character */
    UI_SELECT_ID_EQUIP_ITEM_VIEW = 230,  /* + player: the 3D preview box of the item under that player's cursor */
    UI_SELECT_ID_JOIN_BOT = 300,
    UI_SELECT_ID_JOIN_RANK = 305,
    UI_SELECT_ID_JOIN_MODEL = 310,
    UI_SELECT_ID_JOIN_RANDOM = 320,
    UI_SELECT_ID_JOIN_ACCEPT = 330,
    UI_SELECT_ID_JOIN_BACK = 340
};

/** One player of the character screen. */
typedef struct UI_SelectSeat {
    bool seated;
    bool choosing;
    int cell;     /* roster row of the character */
    int costume;  /* 0 to costumes - 1 */
    int costumes; /* 1 to UI_SELECT_COSTUMES */
} UI_SelectSeat;

/** One player of the equipment screen. */
typedef struct UI_SelectLoadout {
    bool seated;
    bool choosing;
    bool fixed;                          /* the character keeps its own weapons and has no item to turn */
    int column;                          /* the column under the cursor, UI_SELECT_EQUIP_COLUMNS for OK */
    int badge[UI_SELECT_EQUIP_COLUMNS];  /* the archive record of each item's badge */
    char item[UI_SELECT_TEXT];           /* the name of the item under the cursor, empty on OK */
} UI_SelectLoadout;

/**
 * What the game side fills and the select trees read.
 * @invariant Every string is NUL terminated. An empty string is a real answer, an unknown key is not.
 */
typedef struct UI_SelectState {
    int player; /* the player whose turn it is, or the bot a join page edits */
    bool open[UI_SELECT_ROSTER]; /* the characters the profiles unlocked */
    UI_SelectSeat seat[UI_SELECT_PLAYERS];
    UI_SelectLoadout loadout[UI_SELECT_PLAYERS];
    char join_bot[UI_SELECT_TEXT];
    char join_rank[UI_SELECT_TEXT];
    char join_model[UI_SELECT_TEXT];
} UI_SelectState;

/**
 * The one select state both sides share.
 * @return The state, never null.
 */
UI_SelectState *UI_SelectStateGet(void);

/**
 * Copies the game state a select screen shows. The game side defines it and every build of a select tree calls it, so a tree
 * never shows a value of the visit before.
 * @param owner UI_SELECT_OWNER_CHARACTER, UI_SELECT_OWNER_EQUIPMENT or UI_SELECT_OWNER_JOIN.
 * @param state Receives the part of the state that screen reads.
 */
void G_SelectSnapshot(int owner, UI_SelectState *state);

/**
 * Answers where a 3D box of a select screen lies.
 * @param node_id UI_SELECT_ID_CHARACTER_VIEW, UI_SELECT_ID_EQUIP_VIEW or UI_SELECT_ID_EQUIP_ITEM_VIEW plus a player.
 * @param target_w Width of the render target in pixels.
 * @param target_h Height of the render target in pixels.
 * @param out Receives the node rectangle in target pixels.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id that is no 3D box, or MOTECH_ERR_INVALID.
 */
int UI_SelectViewportRect(int node_id, float target_w, float target_h, MwuiRect *out);

#ifdef __cplusplus
}
#endif

#endif
