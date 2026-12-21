/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input of a declarative menu. See mwui_input.h. */
#include "mwui_input.h"

static const MwuiBox *find(const MwuiBox *boxes, int count, int id)
{
    for (int i = 0; boxes && id != 0 && i < count; i++)
        if (boxes[i].focusable && boxes[i].node->id == id)
            return &boxes[i];
    return NULL;
}

void mwui_nav_init(MwuiNav *nav, const MwuiBox *boxes, int count)
{
    nav->focus = mwui_focus_first(boxes, count);
}

static MwuiAction act(MwuiActionKind kind, int id, int delta)
{
    return (MwuiAction){kind, id, delta};
}

MwuiAction mwui_nav_input(MwuiNav *nav, const MwuiBox *boxes, int count, MwuiInput input, float x, float y)
{
    if (!nav || !boxes || count <= 0)
        return act(MWUI_ACT_NONE, 0, 0);
    if (!find(boxes, count, nav->focus))
        nav->focus = mwui_focus_first(boxes, count);
    const MwuiBox *focused = find(boxes, count, nav->focus);
    if ((input == MWUI_IN_LEFT || input == MWUI_IN_RIGHT) && focused &&
        (focused->node->kind == MWUI_SLIDER || focused->node->kind == MWUI_CHOICE || focused->node->kind == MWUI_TABS))
        return act(MWUI_ACT_ADJUST, nav->focus, input == MWUI_IN_LEFT ? -1 : 1);
    switch (input) {
    case MWUI_IN_LEFT:
    case MWUI_IN_RIGHT:
    case MWUI_IN_UP:
    case MWUI_IN_DOWN: {
        const MwuiDir dir = input == MWUI_IN_UP ? MWUI_DIR_UP : input == MWUI_IN_DOWN ? MWUI_DIR_DOWN
                            : input == MWUI_IN_LEFT ? MWUI_DIR_LEFT : MWUI_DIR_RIGHT;
        const int next = mwui_focus_step(boxes, count, nav->focus, dir);
        if (next == nav->focus)
            return act(MWUI_ACT_NONE, nav->focus, 0);
        nav->focus = next;
        return act(MWUI_ACT_FOCUS, next, 0);
    }
    case MWUI_IN_ACCEPT:
        return nav->focus != 0 ? act(MWUI_ACT_ACTIVATE, nav->focus, 0) : act(MWUI_ACT_NONE, 0, 0);
    case MWUI_IN_BACK:
        return act(MWUI_ACT_BACK, 0, 0);
    case MWUI_IN_POINTER_MOVE: {
        const int id = mwui_hit(boxes, count, x, y);
        if (id == 0 || id == nav->focus)
            return act(MWUI_ACT_NONE, nav->focus, 0);
        nav->focus = id;
        return act(MWUI_ACT_FOCUS, id, 0);
    }
    case MWUI_IN_POINTER_PRESS: {
        const int id = mwui_hit(boxes, count, x, y);
        if (id == 0)
            return act(MWUI_ACT_NONE, nav->focus, 0);
        nav->focus = id;
        return act(MWUI_ACT_ACTIVATE, id, 0);
    }
    }
    return act(MWUI_ACT_NONE, 0, 0);
}
