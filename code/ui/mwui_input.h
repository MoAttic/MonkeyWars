/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input of a declarative menu: one translator from a menu input (a direction, accept, back or the pointer) to the one
 * action the screen's code acts on, over the solved boxes of its tree. It holds the focus and nothing else. The mod maps
 * the node id of an action to what the cartridge's own handler runs today, so saves, sounds and page switches stay where
 * they are.
 *
 * Pure C, no SDL, no GL, no clock. It uses mwui_focus_step and mwui_hit of mwui_menu.h. */
#ifndef MWUI_INPUT_H
#define MWUI_INPUT_H

#include "mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MWUI_IN_UP = 0,
    MWUI_IN_DOWN,
    MWUI_IN_LEFT,
    MWUI_IN_RIGHT,
    MWUI_IN_ACCEPT,
    MWUI_IN_BACK,
    MWUI_IN_POINTER_MOVE,
    MWUI_IN_POINTER_PRESS
} MwuiInput;

typedef enum {
    MWUI_ACT_NONE = 0,
    MWUI_ACT_FOCUS,    /* the focus moved to id */
    MWUI_ACT_ACTIVATE, /* id was accepted or pressed */
    MWUI_ACT_ADJUST,   /* the slider id turned by delta, -1 or 1 */
    MWUI_ACT_BACK      /* the screen was asked to go back */
} MwuiActionKind;

typedef struct {
    MwuiActionKind kind;
    int id;
    int delta;
} MwuiAction;

typedef struct {
    int focus; /* the id of the focused button or slider, 0 for none */
} MwuiNav;

/* Focuses the first focusable box, or none when there is none. */
void mwui_nav_init(MwuiNav *nav, const MwuiBox *boxes, int count);

/* Applies one input. (x, y) is the pointer in window pixels and is read for the pointer inputs only. Left and right on a
 * focused slider adjust it by one step and leave the focus. Left and right elsewhere, and up and down, move the focus to the
 * nearest focusable box that way and answer NONE at the edge. A pointer press on nothing answers NONE. A focus that is no
 * longer in the tree is replaced by the first focusable box before the input is read. */
MwuiAction mwui_nav_input(MwuiNav *nav, const MwuiBox *boxes, int count, MwuiInput input, float x, float y);

#ifdef __cplusplus
}
#endif

#endif
