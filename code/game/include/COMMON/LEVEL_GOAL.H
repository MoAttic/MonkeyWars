#ifndef COMMON_LEVEL_GOAL_H
#define COMMON_LEVEL_GOAL_H
#include "TYPES.H"
/* The level goal the rule set picks: its kind (0 rounds, 1 laps, 2 single laps, 3 targets) and the
 * target the players race or fight to. */
typedef struct LevelGoal {
    s32 kind;
    s32 goal;
} LevelGoal;
extern LevelGoal g_currentResultMode;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_LEVEL_GOAL_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_LEVEL_GOAL_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
