/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_team_assign.c
 * @brief The teams of character select on their way to the seats of a match: people and bots, one team for everyone, a match with
 *        every seat taken and choices that do not fit.
 */
#include <stdint.h>
#include <string.h>

#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "qcommon/com_seat.h"
#include "test_check.h"

struct Shared_Game g_gameSettings;

/** Seats the people first and the bots in the join order, as the start of a match does. */
static void seat(int people, int bots) {
    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
    for (int i = 0; i < people; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
    }
    for (int i = 0; i < bots; i++) {
        g_gameSettings.playerSettings[Runner_JoinSlot(i)].enabled = 1;
        g_gameSettings.playerSettings[Runner_JoinSlot(i)].locked = 1;
    }
}

int main(void) {
    enum { PEOPLE = 2, BOTS = 3 };
    static const uint32_t teams[PEOPLE + BOTS] = {3, 0, 1, 4, 2};
    seat(PEOPLE, BOTS);
    G_TeamsClear();
    Test_Check(G_TeamsCount() == 0 && !G_TeamsOneHoldsAll(), "a match has no teams until they are chosen");
    Test_Check(G_TeamOfSeat(0) == TEAM_ASSIGN_NONE && G_TeamOfSeat((uint32_t)Runner_JoinSlot(0)) == TEAM_ASSIGN_NONE, "and nobody has one");

    G_TeamsTake(teams, PEOPLE, PEOPLE + BOTS);
    Test_Check(G_TeamsCount() == 5 && !G_TeamsOneHoldsAll(), "the highest team gives their number");
    for (uint32_t i = 0; i < PEOPLE; i++) {
        Test_Check(G_TeamOfSeat(i) == teams[i], "a person has the team they chose");
    }
    for (int i = 0; i < BOTS; i++) {
        Test_Check(G_TeamOfSeat((uint32_t)Runner_JoinSlot(i)) == teams[PEOPLE + i], "and a bot the one chosen for it");
    }
    Test_Check(G_TeamOfSeat(PEOPLE) == TEAM_ASSIGN_NONE && G_TeamOfSeat(COM_SEAT_MAX) == TEAM_ASSIGN_NONE &&
                   G_TeamOfSeat(UINT32_MAX) == TEAM_ASSIGN_NONE, "a seat with nobody in it has none");

    seat(PEOPLE, BOTS + 1);
    Test_Check(G_TeamOfSeat((uint32_t)Runner_JoinSlot(BOTS)) == TEAM_ASSIGN_NONE, "a bot nobody chose for has none");

    G_TeamsTake((const uint32_t[]){0, 0, 0}, 1, 3);
    Test_Check(G_TeamsCount() == 2 && G_TeamsOneHoldsAll(), "one team for everyone still makes a team match, which may not start");

    static uint32_t full[COM_SEAT_MAX];
    for (uint32_t i = 0; i < COM_SEAT_MAX; i++) {
        full[i] = COM_SEAT_MAX - 1 - i;
    }
    seat(1, COM_SEAT_MAX - 1);
    G_TeamsTake(full, 1, COM_SEAT_MAX);
    Test_Check(G_TeamsCount() == COM_SEAT_MAX, "each fighter may have a team");
    for (int i = 0; i < COM_SEAT_MAX - 1; i++) {
        Test_Check(G_TeamOfSeat((uint32_t)Runner_JoinSlot(i)) == full[1 + i], "up to the last seat");
    }
    G_TeamsTake(full, 1, COM_SEAT_MAX + 1);
    Test_Check(G_TeamsCount() == 0, "more fighters than seats make no teams");
    G_TeamsTake(full, 3, 2);
    Test_Check(G_TeamsCount() == 0, "nor do more people than fighters");
    return 0;
}
