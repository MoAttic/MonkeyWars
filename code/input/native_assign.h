/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Device registry and player assignment (Control Options design, section 7). Pure C, no SDL calls: the input adapter
 * tells it which devices are connected and asks which player owns each. A device id is "kbm" for the keyboard and mouse
 * or "pad:<GUID>:<n>" for a gamepad, n counting same-GUID pads. SDL's instance id is never kept here, so a replugged pad
 * returns to its own player. Players are 1 to 4 in this file's API as in the settings store, 0 is NONE and
 * NATIVE_ASSIGN_UNSET is "no stored choice". Ports are 0 based and only appear in the *_port calls. */
#ifndef NATIVE_ASSIGN_H
#define NATIVE_ASSIGN_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
enum {
    NATIVE_ASSIGN_ID_MAX = 96,    /* an id with its NUL, the settings store's size */
    NATIVE_ASSIGN_PADS = 16,      /* stored pads, the settings store's limit */
    NATIVE_ASSIGN_DEVICES = 1 + NATIVE_ASSIGN_PADS,
    NATIVE_ASSIGN_UNSET = -1,
    NATIVE_ASSIGN_PLAYERS = 4
};
#define NATIVE_ASSIGN_KBM "kbm"
typedef struct {
    char id[NATIVE_ASSIGN_ID_MAX]; /* empty: unused entry */
    int stored;                  /* UNSET, 0 none, 1..4: the choice the file keeps */
    int connected;
    int owner;                   /* 0 none, 1..4: who the device plays for right now */
    long order;                  /* connect order, 0 when never connected this run */
    int held;                    /* inside a match: the player a derived pad had when it dropped out, 0 for none */
} NativeAssignDevice;
typedef struct {
    int auto_mode;               /* 1: nothing was ever chosen, the first edit clears it */
    int locked;                  /* 1 inside a match: the roster is fixed and edits are refused */
    int roster[NATIVE_ASSIGN_PLAYERS];
    NativeAssignDevice dev[NATIVE_ASSIGN_DEVICES]; /* dev[0] is keyboard and mouse (listed first when connected), disconnected until detected */
    long next_order;
} NativeAssign;
/* The part the settings store keeps. */
typedef struct {
    int auto_assign;
    int kbm_player;              /* UNSET, 0, 1..4 */
    int pad_count;
    struct { char id[NATIVE_ASSIGN_ID_MAX]; int player; } pad[NATIVE_ASSIGN_PADS];
} NativeAssignStore;

/* Auto mode, no device connected (keyboard and mouse starts disconnected with owner 0 until detected). */
void native_assign_init(NativeAssign *a);
/* Replace the stored choices (every device starts disconnected, including keyboard and mouse) and resolve. */
void native_assign_import(NativeAssign *a, const NativeAssignStore *store);
/* The choices to keep. In auto mode only the explicit ones are written, never the derived ones. */
void native_assign_export(const NativeAssign *a, NativeAssignStore *store);
/* "pad:<guid>:<n>" with the lowest n that is not connected now. */
void native_assign_pad_id(const NativeAssign *a, const char *guid, char *out, size_t cap);

/* The input adapter says whether a physical keyboard or mouse is detected. Without one it is disconnected, not listed,
 * holds no player slot and offers nothing. Its stored choice stays. The default is absent (0). When present, it follows
 * the exact same assignment, exclusivity, unplug/replug and match-lock rules as any gamepad. */
void native_assign_set_kbm_present(NativeAssign *a, int present);

/* Plugged in and player assignment rules. An owner of 0 is "not plugged in".
 * Keyboard and mouse and gamepads are peer input devices: a player holds at most one device, and players in use are
 * always dense (1 up to k). In auto mode with no stored choices, detected devices are assigned sequentially to players
 * 1 through 4 in connect order; any fifth or later device starts off (owner 0).
 * A file with stored choices is made to fit at import: lowest stored player first, a clash goes to the lowest free
 * player, then gaps close. */

/* A device arrives ("kbm" or "pad:<guid>:<n>"). A known id with a stored player returns to it when the rules allow it,
 * else it takes the lowest free player. An unknown id follows the default. Inside a match a returning device reclaims
 * its seat and a new one waits (unless no device holds player 1 at all). Returns the device index, or -1 when full. */
int native_assign_connect(NativeAssign *a, const char *id);
/* The device leaves. Its stored choice stays for the replug and higher players move down. Returns 0 when the id is not
 * connected. */
int native_assign_disconnect(NativeAssign *a, const char *id);
/* The player numbers (1..4, ascending) the row of this input may offer, written to out. Returns how many. Setting the
 * input to a number it offers (swapping with the device that holds it) leaves the players in use as 1 up to k. Returns
 * 0 inside a match or for an input that is not connected. An input that is off offers only free players. */
int native_assign_choices(const NativeAssign *a, const char *id, int out[NATIVE_ASSIGN_PLAYERS]);
/* Turn an input on (the lowest free player) or off (higher players move down). Returns 1 when the input is in the state
 * asked, 0 and nothing changed when it is refused: inside a match, an unknown or absent input, when all four players
 * are already held, or when turning it off would leave Player 1 with no input while it is the only input playing
 * (Player 1 is never unplugged). The first edit turns auto off and keeps every current owner. */
int native_assign_plug(NativeAssign *a, const char *id, int on);
/* Edit by input: player 0 is OFF (as native_assign_plug), 1..4 is ON with that player when native_assign_choices offers
 * it. Setting an active input to a player another input holds swaps them. Returns 0 and changes nothing otherwise. */
int native_assign_set(NativeAssign *a, const char *id, int player);

/* Player first (Select Players). Player 1 is always plugged in and is never unplugged, with an
 * input or with none. Players 2 to 4 are plugged in while an input plays them, and the players plugged in are always
 * contiguous: PLAYER N can be chosen, and plugged in or out, only while PLAYER N - 1 is plugged in.
 * A mask holds bit p - 1 for player p. */
/* The players plugged in now: bit 0 always, and bit p - 1 for each player 2..4 a connected input plays. */
unsigned native_assign_plugged_players(const NativeAssign *a);
/* Whether PLAYER player (1..4) can be chosen with these players plugged in: player 1 always, player N when N - 1 is. */
int native_assign_player_selectable(unsigned plugged, int player);
/* Whether PLUGGED IN of PLAYER player (1..4) can be turned: never for player 1, else when it can be chosen. */
int native_assign_player_toggleable(unsigned plugged, int player);
/* Device index of the connected input that plays player (1..4), or -1 for none. */
int native_assign_player_device(const NativeAssign *a, int player);
/* PLUGGED IN of a player turned on (the oldest connected input that plays nobody takes it) or off (its input stops
 * playing and higher players move down). Returns 1 when the player is in the state asked, 0 and nothing changed when it
 * is refused: inside a match, player 1 turned off, a player that cannot be chosen, or no spare input to plug in. */
int native_assign_player_plug(NativeAssign *a, int player, int on);
/* INPUT of a player set to the connected input id: an input that plays another player swaps with this player's input,
 * an input that plays nobody takes the player from its input (which then plays nobody), and a player that was not
 * plugged in is plugged in when it can be chosen. Returns 1 when id plays player, 0 and nothing changed otherwise. */
int native_assign_player_give(NativeAssign *a, int player, const char *id);
/* Auto assign: forget every choice and fall back to the default. */
int native_assign_auto(NativeAssign *a);
/* A match starts (1) or ends (0). Starting fixes the roster, so a plug-in during the match is held for the next one. */
void native_assign_lock(NativeAssign *a, int locked);

int native_assign_find(const NativeAssign *a, const char *id);  /* device index or -1 */
int native_assign_owner(const NativeAssign *a, const char *id); /* 0 when none or unknown */
/* Port (0..3) of the keyboard and mouse, or -1. */
int native_assign_kbm_port(const NativeAssign *a);
/* Device index of the connected pad that plays port (0..3), or -1. */
int native_assign_pad_for_port(const NativeAssign *a, int port);
/* What the guest sees: a port is present when a connected device plays it, port 0 always. Inside a match only ports that
 * were present when it began, so a pad returning mid match comes back and a new one waits. */
int native_assign_port_present(const NativeAssign *a, int port);
#ifdef __cplusplus
}
#endif
#endif
