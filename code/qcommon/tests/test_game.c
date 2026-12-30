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
    static const char *const ids[COM_GAMES] = {"ragewars", "turok1", "turok2", "turok3"};
    static const char *const others[] = {"", "fixture", "monkeywars", "turok4", "RageWars"};
    int paks = 0;

    for (int i = 0; i < COM_GAMES; ++i) {
        const Com_Game *game = Com_GameAt(i);
        Test_Check(game && strcmp(game->id, ids[i]) == 0 && Com_GameFind(ids[i]) == game, ids[i]);
        Test_Check(game->title[0] && game->campaign[0], "each game has a title and a campaign");
        Test_Check(Com_GameStoreOf(ids[i]) == game->store, "the store of an id is the one of its row");
        paks += game->store == COM_GAME_STORE_CONTROLLER_PAK;
    }
    Test_Check(paks == 1 && Com_GameStoreOf(COM_GAME_RAGEWARS) == COM_GAME_STORE_CONTROLLER_PAK, "one game writes a Controller Pak");
    for (size_t i = 0; i < sizeof others / sizeof others[0]; ++i)
        Test_Check(!Com_GameFind(others[i]) && Com_GameStoreOf(others[i]) == COM_GAME_STORE_NATIVE, "no game, no Controller Pak");
    Test_Check(!Com_GameFind(nullptr) && Com_GameStoreOf(nullptr) == COM_GAME_STORE_NATIVE, "no id is no game");
    Test_Check(!Com_GameAt(-1) && !Com_GameAt(COM_GAMES), "no game stands outside the table");
    return 0;
}
