/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a bot is doing: the ids of g_playerDefaultBehaviorTable, kept in AiController.state. */
#ifndef AI_NAV_BEHAVIOR_STATE_H
#define AI_NAV_BEHAVIOR_STATE_H

typedef enum BehaviorState {
    BEHAVIOR_PATROL = 0,
    BEHAVIOR_FOLLOW_TARGET = 1,
    BEHAVIOR_ROAM = 2,
    BEHAVIOR_PURSUIT_STRAFE = 3,
    BEHAVIOR_RANGED_COMBAT = 4,
    BEHAVIOR_CLOSE_COMBAT = 5,
    BEHAVIOR_APPROACH = 6,
    BEHAVIOR_RETREAT = 7,
    BEHAVIOR_OBJECT_CHASE = 8,
    BEHAVIOR_MARKER_SEARCH = 9,
    BEHAVIOR_CARRY_MARKER = 10,
    BEHAVIOR_JUMP_ROUTE = 11,
    BEHAVIOR_SEEK_OPEN_GROUND = 12,
    BEHAVIOR_VISIBLE_PURSUIT = 13
} BehaviorState;
#endif
