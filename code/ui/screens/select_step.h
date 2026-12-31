/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The steps a fighter goes through on character select. */
#ifndef UI_SELECT_STEP_H
#define UI_SELECT_STEP_H

#include <stdbool.h>

/** What is chosen for a fighter, in this order, one at a time. */
typedef enum SelectStep { SELECT_STEP_FIGHTER, SELECT_STEP_LEVEL, SELECT_STEP_SKIN, SELECT_STEP_TEAM, SELECT_STEP_DONE } SelectStep;

/** The steps past the first one a fighter has: a bot its level, one with more than one skin its skin, and in a team match its team. */
typedef struct SelectNeeds {
    bool level, skin, team;
} SelectNeeds;

/** Tells whether a fighter has a step. Every fighter is chosen and gets done. */
static inline bool SelectStep_Has(SelectStep step, SelectNeeds needs) {
    switch (step) {
    case SELECT_STEP_LEVEL:
        return needs.level;
    case SELECT_STEP_SKIN:
        return needs.skin;
    case SELECT_STEP_TEAM:
        return needs.team;
    case SELECT_STEP_FIGHTER:
    case SELECT_STEP_DONE:
        break;
    }
    return true;
}

/** Finds the next step a fighter has, SELECT_STEP_DONE after the last one. */
static inline SelectStep SelectStep_After(SelectStep step, SelectNeeds needs) {
    int next = (int)step + 1;
    while (next < SELECT_STEP_DONE && !SelectStep_Has((SelectStep)next, needs)) {
        next++;
    }
    return next < SELECT_STEP_DONE ? (SelectStep)next : SELECT_STEP_DONE;
}

/** Finds the step before one that a fighter has, SELECT_STEP_FIGHTER for the first. */
static inline SelectStep SelectStep_Before(SelectStep step, SelectNeeds needs) {
    int before = (int)step - 1;
    while (before > SELECT_STEP_FIGHTER && !SelectStep_Has((SelectStep)before, needs)) {
        before--;
    }
    return before > SELECT_STEP_FIGHTER ? (SelectStep)before : SELECT_STEP_FIGHTER;
}

#endif
