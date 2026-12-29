/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Starts the match of a cartridge type for a test whose players take no seat of their own, with the limits that the match
 * counters hold, and sets its scores. The real units answer, code/modes/mode_roles.c and mode_score.c. */
#ifndef TEST_MATCH_ROLES_H
#define TEST_MATCH_ROLES_H

#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MATCH_SCORE.H"
#include "modes/mode_state.h"

/** The match types by g_currentResultMode.kind: two with roles, and Blood Lust alone and in teams without. */
enum { ROLES_CAPTURE_THE_FLAG = 0, ROLES_FRAG_TAG = 1, ROLES_NONE = 2, ROLES_TEAM = 3 };

/** Starts the roles with every seat taken, and leaves the settings records as they were. */
static inline void Test_Roles(int kind) {
    enum { ROLE_SEATS = sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0] };
    u8 enabled[ROLE_SEATS];
    for (int i = 0; i < ROLE_SEATS; i++) {
        enabled[i] = g_gameSettings.playerSettings[i].enabled;
        g_gameSettings.playerSettings[i].enabled = 1;
    }
    G_RolesStart(kind);
    for (int i = 0; i < ROLE_SEATS; i++) {
        g_gameSettings.playerSettings[i].enabled = enabled[i];
    }
}

/** Gives a seat of the running match some frags, and some tags or captures. */
static inline void Test_SeatTotal(int seat, int frags, int goals) {
    g_cartridge_host.seats[seat].score = frags;
    g_cartridge_host.seats[seat].objective = goals;
}

/** Gives a team of the running match some frags and some captures. */
static inline void Test_TeamTotal(int team, int frags, int goals) {
    g_cartridge_host.teams[team].score = frags;
    g_cartridge_host.teams[team].objective = goals;
}

#endif
