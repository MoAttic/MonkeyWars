/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The whoosh sweep that covers the main menu before it leaves to the title or the desktop.
 */
#include "ui/screens/title_state.h"

static TitleWhooshPhase phase = TITLE_WHOOSH_IDLE;
static TitleExit target = TITLE_EXIT_NONE;
static int frame;

/**
 * Starts the whoosh sweep toward an exit.
 * @param exit TITLE_EXIT_TITLE or TITLE_EXIT_QUIT.
 * @return 1 when the sweep started, 0 when one is already running or the exit is TITLE_EXIT_NONE.
 */
int TitleWhoosh_Start(TitleExit exit) {
    if (exit != TITLE_EXIT_TITLE && exit != TITLE_EXIT_QUIT) {
        return 0;
    }
    if (phase != TITLE_WHOOSH_IDLE) {
        return 0;
    }
    phase = TITLE_WHOOSH_SWEEP;
    target = exit;
    frame = 0;
    return 1;
}

/**
 * Stops the sweep and forgets the exit.
 */
void TitleWhoosh_Reset(void) {
    phase = TITLE_WHOOSH_IDLE;
    target = TITLE_EXIT_NONE;
    frame = 0;
}

/**
 * Advances the sweep one game tick.
 * @param sounding Non zero while the whoosh voice still sounds.
 * @return The exit to run now, or TITLE_EXIT_NONE while the sweep or the hold goes on.
 */
TitleExit TitleWhoosh_Step(int sounding) {
    if (phase == TITLE_WHOOSH_IDLE || phase == TITLE_WHOOSH_DONE) {
        return TITLE_EXIT_NONE;
    }
    if (phase == TITLE_WHOOSH_SWEEP) {
        if (frame < TITLE_WHOOSH_LAST_FRAME) {
            ++frame;
        }
        if (frame < TITLE_WHOOSH_LAST_FRAME) {
            return TITLE_EXIT_NONE;
        }
        phase = TITLE_WHOOSH_HOLD;
    }
    if (target == TITLE_EXIT_QUIT && sounding) {
        return TITLE_EXIT_NONE;
    }
    phase = TITLE_WHOOSH_DONE;
    return target;
}

/**
 * Puts a finished sweep back in its hold so the next step offers the exit again.
 */
void TitleWhoosh_Retry(void) {
    if (phase == TITLE_WHOOSH_DONE) {
        phase = TITLE_WHOOSH_HOLD;
    }
}

/**
 * The phase of the sweep.
 * @return One of TitleWhooshPhase.
 */
TitleWhooshPhase TitleWhoosh_Phase(void) {
    return phase;
}

/**
 * The frame the screen shows.
 * @return 0 to TITLE_WHOOSH_LAST_FRAME.
 */
int TitleWhoosh_Frame(void) {
    return frame;
}
