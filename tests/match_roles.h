/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Starts the roles of a match for a test whose players take no seat of their own. The real unit answers, code/modes/mode_roles.c. */
#ifndef TEST_MATCH_ROLES_H
#define TEST_MATCH_ROLES_H

#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MATCH_ROLES.H"

/** The match types by g_currentResultMode.kind. Neither of the last two has a role. */
enum { ROLES_CAPTURE_THE_FLAG = 0, ROLES_FRAG_TAG = 1, ROLES_NONE = 2 };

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

#endif
