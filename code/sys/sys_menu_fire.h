/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_MENU_FIRE_H
#define SYS_MENU_FIRE_H
#include <stdbool.h>
#include <stdint.h>

#include "input/in_actions.h"
#include "motech/pointer.h"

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

/* Tracks the latch of an action on a tick the menus take no input (no menu up, or the console open). An action that is
 * held, or whose press edge is set, is latched, so a button that is already down when a menu opens never fires until it
 * is released and pressed again. The latch clears on a tick that sees the action neither down nor pressed. */
static inline void sys_menu_hold(bool *fired, bool down, bool edge) {
    *fired = down || edge;
}

/* Gives the menu action a pointer event already sent, as one bit of IN_MenuTarget, or 0. A left click confirms and a right
 * click goes back, and both buttons are bound to that action as well, so the bind of the same click must not send it again. */
static inline uint32_t sys_menu_clicked(MoTechPointerEventKind kind) {
    switch (kind) {
    case MOTECH_POINTER_PRESS: return 1u << (unsigned)IN_MENU_CONFIRM;
    case MOTECH_POINTER_BACK: return 1u << (unsigned)IN_MENU_BACK;
    case MOTECH_POINTER_MOVE:
    case MOTECH_POINTER_RELEASE:
    case MOTECH_POINTER_WHEEL:
    default: return 0;
    }
}

#endif
