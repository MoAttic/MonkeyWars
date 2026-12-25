/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_team_confirm.c
 * @brief The team wheel confirms once accept is held over a chosen team. The choice lives in the rank byte of the settings
 *        record, which the wheel writes, and never in the byte beside it.
 */
#include "COMMON/CONTROL.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "MENU/TEAMMENU.H"
#include "TYPES.H"
#include "test_check.h"

extern s32 Cteamselect_TryConfirmTeamChoice(TeamMenu *menu, SharedPlayer *player);

enum { ACCEPT = 0x8000, OTHER_BUTTONS = 0x7FFF, NO_TEAM = 0xFF, ON_TEAM = 2 };

/**
 * Asks for the confirm of one player.
 * @param buttons The buttons the pad holds.
 * @param rank The rank byte of the settings record.
 * @param team The team byte of the settings record.
 * @param cursor Receives where the cursor of the wheel is afterwards.
 * @return The answer.
 */
static s32 confirm(int buttons, int rank, int team, s32 *cursor) {
    static SharedPlayer player;
    static ControllerProfile pad;
    static Shared_PlayerSettingsRecord record;
    TeamMenu menu = {.cursor = ON_TEAM};
    pad.buttons = buttons;
    record.rank = (u8)rank;
    record.team = (u8)team;
    player.controller = (void *)&pad;
    player.record = (void *)&record;
    const s32 answer = Cteamselect_TryConfirmTeamChoice(&menu, &player);
    *cursor = menu.cursor;
    return answer;
}

int main(void) {
    s32 cursor;
    for (int rank = 0; rank < 4; rank++) {
        Test_Check(confirm(ACCEPT, rank, NO_TEAM, &cursor) == 1 && cursor == -1, "a chosen team confirms and leaves the wheel");
        Test_Check(confirm(OTHER_BUTTONS, rank, 0, &cursor) == 0 && cursor == ON_TEAM, "a chosen team waits for accept");
    }
    Test_Check(confirm(ACCEPT, NO_TEAM, 0, &cursor) == 0 && cursor == ON_TEAM, "accept with no team chosen confirms nothing");
    Test_Check(confirm(0, NO_TEAM, NO_TEAM, &cursor) == 0 && cursor == ON_TEAM, "an idle wheel stays");
    for (int rank = 0; rank <= NO_TEAM; rank++) {
        Test_Check(confirm(ACCEPT, rank, NO_TEAM, &cursor) == (rank != NO_TEAM), "only the empty rank refuses accept");
    }
    for (int bit = 0; bit < 16; bit++) {
        const int button = (int)(1u << (unsigned)bit);
        Test_Check(confirm(button, 0, 0, &cursor) == (button == ACCEPT), "only the accept bit confirms");
    }
    return 0;
}
