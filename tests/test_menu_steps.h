/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pace of the original's menus as the tests measure it: one picture stands for two of its 60 frames a second, and a screen
 * takes a count of pictures each way, read off its film. A test that steps the menus one picture at a time sees picture 1 after
 * the first step, and hears of an end on the step after it. ui_test_menu_transition holds the seconds of the game to the film and
 * steps the same ways at every other rate. */
#ifndef TEST_MENU_STEPS_H
#define TEST_MENU_STEPS_H

#define MENU_STEP (2.0 / 60.0)

/* The step on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) / MENU_STEP))

/* One step long enough for a whole sweep. */
#define SWEEP_WHOLE (2.0)

enum {
    STEPS_IN = 6,         /* a pane unfolds, up to the step that finds it at rest */
    STEPS_OUT = 6,        /* a pane folds, up to the step that finds nothing of it */
    STEPS_BARE = 1,       /* the bare rock after that step, up to the one before the next pane starts */
    STEPS_DOORS_LEAD = 1, /* the steel slides past the sides of the picture before it shows */
    STEPS_DOORS_IN = 5,   /* the steel slides in and lands */
    STEPS_DOORS_OUT = 3,  /* the steel slides away */
    STEPS_LATE = 10,      /* from the step the steel lands on to the late pictures whole */
    STEPS_ARENA = 8,      /* the glass of an empty bay clears */
    STEPS_BAY_IN = 6      /* a fighter bay widens */
};

#endif
