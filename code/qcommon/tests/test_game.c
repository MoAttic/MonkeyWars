/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The games of MonkeyWars are equal rows of one table, and Turok: Rage Wars alone keeps its progress on a Controller Pak. */
#include <string.h>

#include "qcommon/com_game.h"
#include "test_check.h"

/**
 * Runs the checks of the table of games.
 * @return 0 when every check passed.
 */
int main(void)
{
    static const char *const ids[] = {"ragewars", "turok1", "turok2", "turok3"};
    static const char *const others[] = {"", "fixture", "monkeywars", "turok4", "RageWars"};
    static const char *const titles[] = {"Turok Rage Wars", "Turok 1", "Turok 2", "Turok 3"};
    int paks = 0;

    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; ++i) {
        const Com_Game *game = Com_GameFind(ids[i]);
        Test_Check(game && strcmp(game->id, ids[i]) == 0, ids[i]);
        Test_Check(strcmp(game->title, titles[i]) == 0, "each game has its menu title");
        Test_Check(Com_GameStoreOf(ids[i]) == game->store, "the store of an id is the one of its row");
        paks += game->store == COM_GAME_STORE_CONTROLLER_PAK;
    }
    Test_Check(paks == 1 && Com_GameStoreOf(COM_GAME_RAGEWARS) == COM_GAME_STORE_CONTROLLER_PAK, "one game writes a Controller Pak");
    for (size_t i = 0; i < sizeof others / sizeof others[0]; ++i)
        Test_Check(!Com_GameFind(others[i]) && Com_GameStoreOf(others[i]) == COM_GAME_STORE_NATIVE, "no game, no Controller Pak");
    Test_Check(!Com_GameFind(nullptr) && Com_GameStoreOf(nullptr) == COM_GAME_STORE_NATIVE, "no id is no game");
    return 0;
}
