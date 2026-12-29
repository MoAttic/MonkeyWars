/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The teams of the next match. See PORT/TEAM_ASSIGN.H.
 */
#include "PORT/TEAM_ASSIGN.H"

#include <string.h>

#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/RUNNER_MATCH.H"
#include "qcommon/com_seat.h"

/** The teams of the people, then those of the bots. */
static struct {
    uint32_t team[COM_SEAT_MAX];
    uint32_t people, count; /* no fighters while there are no teams */
} s_teams;

void G_TeamsClear(void) {
    memset(&s_teams, 0, sizeof s_teams);
}

void G_TeamsTake(const uint32_t *teams, uint32_t people, uint32_t count) {
    G_TeamsClear();
    if (count > COM_SEAT_MAX || people > count) {
        return;
    }
    memcpy(s_teams.team, teams, count * sizeof *teams);
    s_teams.people = people;
    s_teams.count = count;
}

uint32_t G_TeamsCount(void) {
    uint32_t most = 1;
    for (uint32_t i = 0; i < s_teams.count; i++) {
        most = s_teams.team[i] > most ? s_teams.team[i] : most;
    }
    return s_teams.count > 0 ? most + 1 : 0;
}

bool G_TeamsOneHoldsAll(void) {
    for (uint32_t i = 1; i < s_teams.count; i++) {
        if (s_teams.team[i] != s_teams.team[0]) {
            return false;
        }
    }
    return s_teams.count > 0;
}

uint32_t G_TeamOfSeat(uint32_t seat) {
    if (seat >= COM_SEAT_MAX || g_gameSettings.playerSettings[seat].enabled != 1) {
        return TEAM_ASSIGN_NONE;
    }
    if (!g_gameSettings.playerSettings[seat].locked) {
        return seat < s_teams.people ? s_teams.team[seat] : TEAM_ASSIGN_NONE;
    }
    /* Join_SeatJoinRequests seats the bots in the join order. */
    uint32_t fighter = s_teams.people;
    for (int order = 0; Runner_JoinSlot(order) != (int)seat; order++) {
        const Shared_PlayerSettingsRecord *before = &g_gameSettings.playerSettings[Runner_JoinSlot(order)];
        fighter += before->enabled == 1 && before->locked;
    }
    return fighter < s_teams.count ? s_teams.team[fighter] : TEAM_ASSIGN_NONE;
}
