/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The games that MonkeyWars hosts. MonkeyWars is the engine and the port. Turok: Rage Wars is one game on it, beside
 * Turok 1, Turok 2 and Turok 3, and each is one row of the same table.
 *
 * A row says where the progress of its game is kept. Turok: Rage Wars keeps it on a Controller Pak. Every other game, every
 * mod and every pack keeps it in the save files of MonkeyWars (trials/player_save.h).
 */
#ifndef COM_GAME_H
#define COM_GAME_H

#ifdef __cplusplus
extern "C" {
#endif

/** The id of Turok: Rage Wars, which is also its folder below <user>/games and <user>/overrides. */
#define COM_GAME_RAGEWARS "ragewars"

/** What the name of a cartridge level starts with. The name of an arena starts with the id of its pack. */
#define COM_GAME_LEVEL_PREFIX COM_GAME_RAGEWARS ":"

/** The name of a cartridge level and the folder of its light. PRIu32 for the number of the level stands behind each. */
#define COM_GAME_LEVEL_NAME COM_GAME_LEVEL_PREFIX "%04"
#define COM_GAME_LEVEL_LIGHT "levels/" COM_GAME_RAGEWARS "-light/%04"

/** Where the progress of a game is kept. */
typedef enum Com_GameStore {
    COM_GAME_STORE_NATIVE,        /* the save files of MonkeyWars */
    COM_GAME_STORE_CONTROLLER_PAK /* the player note of a Controller Pak */
} Com_GameStore;

/** One game. */
typedef struct Com_Game {
    const char *id;    /* the id of its packs */
    const char *title; /* the name the menus give the game, with no subtitle and no colon */
    Com_GameStore store;
} Com_Game;

/**
 * Finds a game.
 * @param id The id of a game, a mod or a pack.
 * @return The game, or nullptr for an id that is no game.
 */
const Com_Game *Com_GameFind(const char *id);

/**
 * Tells where the progress of a game, a mod or a pack is kept.
 * @param id Its id.
 * @return The store of the game. A mod and a pack are no game of the table, and theirs is COM_GAME_STORE_NATIVE.
 */
Com_GameStore Com_GameStoreOf(const char *id);

#ifdef __cplusplus
}
#endif

#endif
