/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The table of the games. See com_game.h.
 */
#include "qcommon/com_game.h"

#include <string.h>

/** How many games there are. */
enum { GAMES = 4 };

static const Com_Game k_games[GAMES] = {
    {COM_GAME_RAGEWARS, "Turok: Rage Wars", COM_GAME_STORE_CONTROLLER_PAK},
    {"turok1", "Turok: Dinosaur Hunter", COM_GAME_STORE_NATIVE},
    {"turok2", "Turok 2: Seeds of Evil", COM_GAME_STORE_NATIVE},
    {"turok3", "Turok 3: Shadow of Oblivion", COM_GAME_STORE_NATIVE},
};

/**
 * Finds a game.
 * @param id The id of a game, a mod or a pack, or nullptr.
 * @return The game, or nullptr for an id that is no game.
 */
const Com_Game *Com_GameFind(const char *id)
{
    for (int i = 0; id && i < GAMES; ++i)
        if (strcmp(k_games[i].id, id) == 0)
            return &k_games[i];
    return nullptr;
}

/**
 * Tells where the progress of a game, a mod or a pack is kept.
 * @param id Its id, or nullptr.
 * @return The store of the game, or COM_GAME_STORE_NATIVE for an id that is no game of the table.
 */
Com_GameStore Com_GameStoreOf(const char *id)
{
    const Com_Game *game = Com_GameFind(id);
    return game ? game->store : COM_GAME_STORE_NATIVE;
}
