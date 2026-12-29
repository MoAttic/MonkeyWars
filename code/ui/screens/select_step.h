/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The steps a fighter goes through on character select. */
#ifndef UI_SELECT_STEP_H
#define UI_SELECT_STEP_H

#include <stdbool.h>

/** What is chosen for a fighter, in this order: a person goes from the fighter to the team, and a match without teams ends before it. */
typedef enum SelectStep { SELECT_STEP_FIGHTER, SELECT_STEP_LEVEL, SELECT_STEP_TEAM, SELECT_STEP_DONE } SelectStep;

/**
 * Finds the step after one.
 * @param step The step.
 * @param leveled Whether the fighter is a bot that plays on a level.
 * @param teams Whether the match plays in teams.
 * @return The next step, SELECT_STEP_DONE for a fighter who is ready.
 */
static inline SelectStep SelectStep_After(SelectStep step, bool leveled, bool teams) {
    if (step == SELECT_STEP_FIGHTER && leveled) {
        return SELECT_STEP_LEVEL;
    }
    return step < SELECT_STEP_TEAM && teams ? SELECT_STEP_TEAM : SELECT_STEP_DONE;
}

/** Finds the step before one, SELECT_STEP_FIGHTER for the first. From SELECT_STEP_DONE that is the last step the fighter has. */
static inline SelectStep SelectStep_Before(SelectStep step, bool leveled, bool teams) {
    if (step == SELECT_STEP_DONE && teams) {
        return SELECT_STEP_TEAM;
    }
    return step > SELECT_STEP_LEVEL && leveled ? SELECT_STEP_LEVEL : SELECT_STEP_FIGHTER;
}

#endif
