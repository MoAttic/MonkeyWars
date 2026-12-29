/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Player Select, screen 19: every local player picks who to play as from the pak in the own controller, or makes a new
 * player on it.
 *
 * One player has the steel square in the middle. Two to four players have a corner each and the square tells how far everyone
 * is. With five to eight, player 5 takes the corner of player 1 once player 1 is ready, player 6 the one of player 2 and so on,
 * and waits until then. Every player has a cursor of the own. A player somebody took from a shared pak is greyed for the
 * others. Every player who picks can go on as a guest, whatever the pak holds, and nothing is saved for a guest.
 *
 * The state here loads no player into the game and opens no page: PlayerSelect_Act answers what the game has to do.
 */
#ifndef PLAYER_SELECT_H
#define PLAYER_SELECT_H

#include <stdbool.h>

#include "qcommon/com_seat.h"
#include "ui/mwui_input.h"
#include "ui/screens/pak_card.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The screen owner, the most players and the corners they pick in. */
enum { PLAYER_SELECT_OWNER = 19, PLAYER_SELECT_MOST = COM_SEAT_LOCAL_MAX, PLAYER_SELECT_CORNERS = 4 };

/** The rows of one player. The places of the pak come first. */
typedef enum PlayerSelectRow {
    PLAYER_ROW_CREATE = PAK_PLAYERS,
    PLAYER_ROW_GUEST,
    PLAYER_ROW_BACK,
    PLAYER_ROW_LETTER,     /* the letter being typed: left and right move it and a press is done */
    PLAYER_ROW_LETTER_ODD, /* the same row after every other turn of a letter, so that each turn is a move that is heard */
    PLAYER_ROW_LETTER_UP,  /* up from the letter: the next letter of the order */
    PLAYER_ROW_LETTER_DOWN,
    PLAYER_ROW_ARROW_UP,   /* the drawn arrows, for the pointer */
    PLAYER_ROW_ARROW_DOWN,
    PLAYER_ROW_ARROW_LEFT, /* to the letter before and after */
    PLAYER_ROW_ARROW_RIGHT,
    PLAYER_ROW_DONE,
    PLAYER_ROW_COUNT
} PlayerSelectRow;

/** No row at all. */
enum { PLAYER_ROW_NONE = -1 };

/** What a player picked when it is no place of the pak. */
enum { PLAYER_PICK_GUEST = -1 };

/** How far a player is. */
typedef enum PlayerSelectPhase {
    PLAYER_WAITING = 0, /* the corner still belongs to another player */
    PLAYER_PICKING,
    PLAYER_NAMING,
    PLAYER_READY
} PlayerSelectPhase;

/** One player. */
typedef struct PlayerSelectPanel {
    PlayerSelectPhase phase;
    int slot;      /* the controller whose pak is read */
    int row;       /* the row under the cursor */
    int top;       /* the first row of the list that shows */
    int pick;      /* what a ready player took: a place of the pak or PLAYER_PICK_GUEST */
    int cursor;    /* the letter being typed */
    int turns;     /* counts the turned letters */
    char name[PAK_NAME_BYTES]; /* the name being typed, ended by the first letter never visited */
    const char *notice; /* why the last action failed, or nullptr */
    PakPlayers pak;
} PlayerSelectPanel;

/** The players. */
typedef struct PlayerSelectState {
    int players;
    int typist; /* the player the keyboard types for */
    PlayerSelectPanel panel[PLAYER_SELECT_MOST];
} PlayerSelectState;

/** What an action asks of the game. */
typedef enum PlayerSelectWish {
    PLAYER_WISH_NOTHING = 0,
    PLAYER_WISH_PICK, /* load the pick of a player, then answer with PlayerSelect_Ready or PlayerSelect_Refuse */
    PLAYER_WISH_LEAVE /* go back to the page before */
} PlayerSelectWish;

/** The answer to an action. */
typedef struct PlayerSelectAnswer {
    PlayerSelectWish wish;
    int player; /* who picked */
    int pick;   /* a place of the pak or PLAYER_PICK_GUEST */
} PlayerSelectAnswer;

/**
 * Gives the node id of a row of a player.
 * @param player Zero based player.
 * @param row A PlayerSelectRow value or a place of the pak.
 * @return The id, above zero.
 */
static inline int PlayerSelect_Id(int player, int row)
{
    return 1 + player * PLAYER_ROW_COUNT + row;
}

/**
 * Starts the page: the first four players pick and the others wait.
 * @param players 1 to PLAYER_SELECT_MOST.
 * @param slot The controller whose pak the one player of a page for one reads. With more players each reads the own.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a count or a slot out of range.
 */
int PlayerSelect_Begin(int players, int slot);

/**
 * Gives the state the page shows.
 * @return The one state.
 */
PlayerSelectState *PlayerSelect_State(void);

/**
 * Finds the player who has a corner now.
 * @param corner 0 to PLAYER_SELECT_CORNERS minus one, upper left first.
 * @return The zero based player, or -1 for a corner nobody has.
 */
int PlayerSelect_Corner(int corner);

/**
 * Lists the rows of a player who picks, without BACK, in the order they stand in.
 * @param player Zero based player.
 * @param rows Receives them.
 * @return How many there are.
 */
int PlayerSelect_Rows(int player, int rows[PLAYER_ROW_COUNT]);

/**
 * Gives the rows of a list that show at once.
 * @return Five in the square and three in a corner.
 */
int PlayerSelect_Shown(void);

/**
 * Tells whether a player can take a row. Any other row is greyed and the cursor passes it.
 * @param player Zero based player.
 * @param row The row.
 * @return True for a row that does something.
 */
bool PlayerSelect_Can(int player, int row);

/**
 * Gives the row the cursor of a player stands on.
 * @param player Zero based player.
 * @return Its node id, or 0 for a player with no corner.
 */
int PlayerSelect_Focus(int player);

/**
 * Takes one action of the page.
 * @param action The action. Its id names the player, or its seat does for an action with no row.
 * @param answer Receives what the game has to do.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing argument or an unknown kind, or MOTECH_ERR_NOT_FOUND for a row nobody has
 *         now.
 */
int PlayerSelect_Act(const MwuiAction *action, PlayerSelectAnswer *answer);

/**
 * Applies the keys typed on a keyboard to the name of the player it types for, once a frame.
 * @param answer Receives what the game has to do.
 * @return True when a key changed something, so the page is built again.
 */
bool PlayerSelect_Keys(PlayerSelectAnswer *answer);

/**
 * Gives the player the keyboard types for: the first one, or the one whose name was tapped last.
 * @return The zero based player, or -1 while that player types no name.
 */
int PlayerSelect_Typist(void);

/**
 * Notes that the game loaded the pick of a player. The next player of the corner takes it.
 * @param player Zero based player.
 * @param pick What was picked.
 */
void PlayerSelect_Ready(int player, int pick);

/**
 * Notes that the pick of a player failed. The player picks again from what the pak holds now.
 * @param player Zero based player.
 * @param why Words that last, at most 24 of them across a corner.
 */
void PlayerSelect_Refuse(int player, const char *why);

/**
 * Tells whether every player is ready.
 * @return True when the page is done.
 */
bool PlayerSelect_AllReady(void);

/**
 * Builds the tree of the page.
 * @param state Unused, the page keeps one state.
 * @param focus_id Receives the row of the first player who has one.
 * @return The root node, valid until the next build.
 */
const MwuiNode *PlayerSelect_Build(void *state, int *focus_id);

/**
 * Builds the open page again once the window has another shape, so each corner stays in the middle of its quarter. Called once
 * a menu tick.
 * @return MOTECH_OK or the refusal of the build.
 */
int PlayerSelect_Tick(void);

#ifdef __cplusplus
}
#endif

#endif
