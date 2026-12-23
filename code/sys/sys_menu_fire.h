/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_MENU_FIRE_H
#define SYS_MENU_FIRE_H
#include <stdbool.h>

/* The fire latch of one menu action. A render frame can run several fixed ticks, and the press edge of an action stays
 * true through all of them, so a tap that was down and up again inside the frame (down false, edge true) reaches every
 * tick of the frame. The latch fires the first tick of an edge and holds until a tick sees the action neither down nor
 * pressed, so one tap sends one menu input however many ticks the frame ran. */

/* Decides whether one tick sends the menu input of an action, and updates the latch.
 * fired is the latch of the action, down whether the action is held and edge whether its press edge is set. Answers true
 * on the tick the input is sent. */
static inline bool sys_menu_fire(bool *fired, bool down, bool edge) {
    if (!down && !edge) {
        *fired = false;
        return false;
    }
    if (!edge || *fired)
        return false;
    *fired = true;
    return true;
}

#endif
