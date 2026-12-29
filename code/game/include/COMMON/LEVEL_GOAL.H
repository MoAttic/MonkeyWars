#ifndef COMMON_LEVEL_GOAL_H
#define COMMON_LEVEL_GOAL_H
#include "TYPES.H"
#include <stddef.h>
/* The level goal the rule set picks: its kind (0 rounds, 1 laps, 2 single laps, 3 targets) and the
 * target the players race or fight to. */
typedef struct LevelGoal {
    s32 kind;
    s32 goal;
} LevelGoal;
extern LevelGoal g_currentResultMode;
struct Preset;
/* Writes the goal line of a stage as its match start shows it, empty for a kind with no goal. */
void Scene_GoalLine(const LevelGoal *levelGoal, const struct Preset *preset, s32 playMode, char *goal, size_t size);
#if defined(__has_include)
#endif
#endif
