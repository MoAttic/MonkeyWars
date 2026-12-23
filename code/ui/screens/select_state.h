/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module State shared by the character, equipment and join screens (owners 7, 8 and 12) and the game side action router.
 */
#ifndef UI_SELECT_STATE_H
#define UI_SELECT_STATE_H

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
/** Equipment columns a player turns: two armor, two weapon and one gadget column. */
constexpr int UI_SELECT_EQUIP_COLUMNS = 5;
/** Longest text value, with its terminator. */
constexpr size_t UI_SELECT_TEXT = 48;

/** Node ids of the select trees. Ids are unique across the three screens so one action handler reads them directly. */
enum {
    UI_SELECT_ID_NONE = 0,
    UI_SELECT_ID_CHARACTER_CHOICE = 100, /* + player: cycles that player's character */
    UI_SELECT_ID_CHARACTER_VIEW = 110,   /* + player: the 3D preview box of that player */
    UI_SELECT_ID_CHARACTER_READY = 120,  /* + player: the confirm button of that player */
    UI_SELECT_ID_CHARACTER_BACK = 130,
    UI_SELECT_ID_EQUIP_CHOICE = 200,     /* + column: cycles the item of that column */
    UI_SELECT_ID_EQUIP_VIEW = 210,       /* the 3D preview box of the player's character */
    UI_SELECT_ID_EQUIP_CONFIRM = 220,
    UI_SELECT_ID_EQUIP_BACK = 230,
    UI_SELECT_ID_JOIN_RANK = 300,
    UI_SELECT_ID_JOIN_MODEL = 310,
    UI_SELECT_ID_JOIN_RANDOM = 320,
    UI_SELECT_ID_JOIN_ACCEPT = 330,
    UI_SELECT_ID_JOIN_BACK = 340
};

/**
 * What the game side fills and the select text callbacks read.
 * @invariant Every string is NUL terminated. An empty string is a real answer, an unknown key is not.
 */
typedef struct UI_SelectState {
    int owner;
    int player; /* the player an equipment or join page is for */
    char character_name[UI_SELECT_PLAYERS][UI_SELECT_TEXT];
    char character_phase[UI_SELECT_PLAYERS][UI_SELECT_TEXT];
    float ready[UI_SELECT_PLAYERS]; /* 0 to 1, how far the player's confirm has run */
    char equip_name[UI_SELECT_EQUIP_COLUMNS][UI_SELECT_TEXT];
    float equip_level[UI_SELECT_EQUIP_COLUMNS];
    char join_rank[UI_SELECT_TEXT];
    char join_model[UI_SELECT_TEXT];
} UI_SelectState;

/**
 * The one select state both sides share.
 * @return The state, never null.
 */
UI_SelectState *UI_SelectStateGet(void);

/**
 * Solves the tree of a select screen and answers where one node lies.
 * @param owner UI_SELECT_OWNER_CHARACTER or UI_SELECT_OWNER_EQUIPMENT, the two screens on the symmetric Machine Console
 *        Frame. The bays are the frame's openings, so the rectangle is the frame's box for the bay.
 * @param node_id Id of the node, such as UI_SELECT_ID_CHARACTER_VIEW plus a player.
 * @param target_w Width of the render target in pixels.
 * @param target_h Height of the render target in pixels.
 * @param out Receives the node rectangle in target pixels.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an owner or node the screen has not, or MOTECH_ERR_INVALID.
 */
int UI_SelectViewportRect(int owner, int node_id, float target_w, float target_h, MwuiRect *out);

#ifdef __cplusplus
}
#endif

#endif
