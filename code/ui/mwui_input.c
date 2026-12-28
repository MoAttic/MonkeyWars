/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input of a declarative menu. See mwui_input.h. */
#include "mwui_input.h"

#include "motech/status.h"

static const MwuiBox *find(const MwuiBox *boxes, int count, int id)
{
    for (int i = 0; boxes && id != 0 && i < count; i++)
        if (boxes[i].focusable && boxes[i].node->id == id)
            return &boxes[i];
    return NULL;
}

void mwui_nav_init(MwuiNav *nav, const MwuiBox *boxes, int count)
{
    if (!nav)
        return;
    nav->focus = mwui_focus_first(boxes, count);
    nav->events = 0; /* a new screen owes no sound, whatever the storage held */
    (void)motech_pointer_state_init(&nav->pointer);
}

/**
 * Moves the focus to an id, raising the move sound when the id is another row. A focus that leaves every row sounds nothing.
 * @param nav the navigation
 * @param id the id the focus moves to
 */
static void focus_to(MwuiNav *nav, int id)
{
    if (id != 0 && id != nav->focus)
        nav->events = (int)((unsigned)nav->events | (unsigned)MWUI_EVENT_MOVE_SOUND);
    nav->focus = id;
}

int mwui_nav_take_events(MwuiNav *nav)
{
    const int events = nav ? nav->events : 0;
    if (nav)
        nav->events = 0;
    return events;
}

static MwuiAction act(MwuiActionKind kind, int id, int delta)
{
    return (MwuiAction){.kind = kind, .id = id, .delta = delta};
}

/**
 * Finds the kind of the node a row id names.
 * @param boxes the solved boxes
 * @param count the box count
 * @param id the row id
 * @return the kind, or MWUI_LABEL for an id with no focusable box
 */
static MwuiKind kind_of(const MwuiBox *boxes, int count, int id)
{
    const MwuiBox *b = find(boxes, count, id);
    return b ? b->node->kind : MWUI_LABEL;
}

/**
 * Names the row bit of an action on a node, as MwuiSay tells.
 * @param node the row
 * @param kind the kind of the action
 * @return one MWUI_EVENT_* bit, or 0 for an action that counts as nothing
 */
static int event_of(const MwuiNode *node, MwuiActionKind kind)
{
    const bool slider = node->kind == MWUI_SLIDER;
    if (kind == MWUI_ACT_ADJUST || kind == MWUI_ACT_LEVEL) {
        if (slider)
            return node->say == MWUI_SAY_LEVEL ? MWUI_EVENT_LEVEL : 0;
        return MWUI_EVENT_TURN;
    }
    if (kind != MWUI_ACT_ACTIVATE || slider)
        return 0;
    switch (node->say) {
    case MWUI_SAY_REFUSAL:
        return MWUI_EVENT_REFUSE;
    case MWUI_SAY_TURN:
        return MWUI_EVENT_TURN;
    case MWUI_SAY_STRAP:
        return MWUI_EVENT_STRAP;
    case MWUI_SAY_PRESS:
        return 0;
    default:
        break;
    }
    if (node->kind == MWUI_CHOICE || node->kind == MWUI_TABS)
        return MWUI_EVENT_TURN;
    return node->strap ? MWUI_EVENT_STRAP : 0;
}

/**
 * Raises the row bit of the action an input answers.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param action the action
 * @return the action
 */
static MwuiAction told(MwuiNav *nav, const MwuiBox *boxes, int count, MwuiAction action)
{
    const MwuiBox *box = find(boxes, count, action.id);
    if (box)
        nav->events = (int)((unsigned)nav->events | (unsigned)event_of(box->node, action.kind));
    return action;
}

int mwui_nav_pointer(MwuiNav *nav, const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale,
                     const MoTechPointerEvent *event, MwuiAction *out)
{
    if (out)
        *out = act(MWUI_ACT_NONE, 0, 0);
    if (!nav || !boxes || !theme || !event || !out || count <= 0 || count > MWUI_POINTER_MAX_BOXES)
        return MOTECH_ERR_INVALID;
    MoTechPointerBox solved[MWUI_POINTER_MAX_BOXES];
    const int n = mwui_pointer_boxes(boxes, count, theme, scale, solved, MWUI_POINTER_MAX_BOXES);
    if (n < 0)
        return MOTECH_ERR_INVALID;
    MoTechPointerGesture gesture = {0};
    const int status = motech_pointer_step(&nav->pointer, solved, (size_t)n, event, &gesture);
    if (status != MOTECH_OK)
        return status;
    const int id = (int)gesture.id;
    switch (gesture.kind) {
    case MOTECH_GESTURE_HOVER:
        if (id != nav->focus) {
            focus_to(nav, id);
            *out = act(MWUI_ACT_FOCUS, id, 0);
        }
        break;
    case MOTECH_GESTURE_ACTIVATE:
        focus_to(nav, id);
        *out = act(MWUI_ACT_ACTIVATE, id, 0);
        break;
    case MOTECH_GESTURE_SET_LEVEL:
        focus_to(nav, id);
        *out = act(MWUI_ACT_LEVEL, id, 0);
        out->level = gesture.fraction;
        break;
    case MOTECH_GESTURE_TURN:
        focus_to(nav, id);
        *out = act(MWUI_ACT_ADJUST, id, gesture.turn);
        break;
    case MOTECH_GESTURE_WHEEL_TURN: {
        const MwuiKind kind = kind_of(boxes, count, id);
        const MwuiBox *over = find(boxes, count, id);
        focus_to(nav, id);
        if (kind == MWUI_SLIDER || kind == MWUI_CHOICE || kind == MWUI_TABS || (over && over->node->wheels))
            *out = act(MWUI_ACT_ADJUST, id, gesture.turn);
        break;
    }
    case MOTECH_GESTURE_BACK:
        *out = act(MWUI_ACT_BACK, 0, 0);
        break;
    case MOTECH_GESTURE_NONE:
        break;
    }
    *out = told(nav, boxes, count, *out);
    return MOTECH_OK;
}

/**
 * Answers one input. The row bit of the answer is not raised yet.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param input the input
 * @param x the pointer x
 * @param y the pointer y
 * @return the action
 */
static MwuiAction answer(MwuiNav *nav, const MwuiBox *boxes, int count, MwuiInput input, float x, float y)
{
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
        MwuiDir dir;
        if (input == MWUI_IN_UP)
            dir = MWUI_DIR_UP;
        else if (input == MWUI_IN_DOWN)
            dir = MWUI_DIR_DOWN;
        else
            dir = input == MWUI_IN_LEFT ? MWUI_DIR_LEFT : MWUI_DIR_RIGHT;
        const int next = mwui_focus_step(boxes, count, nav->focus, dir);
        if (next == nav->focus)
            return act(MWUI_ACT_NONE, nav->focus, 0);
        focus_to(nav, next);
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
        focus_to(nav, id);
        return act(MWUI_ACT_FOCUS, id, 0);
    }
    case MWUI_IN_POINTER_PRESS: {
        const int id = mwui_hit(boxes, count, x, y);
        if (id == 0)
            return act(MWUI_ACT_NONE, nav->focus, 0);
        focus_to(nav, id);
        return act(MWUI_ACT_ACTIVATE, id, 0);
    }
    case MWUI_IN_OPTIONS:
        for (int i = 0; i < count; i++)
            if (boxes[i].focusable && boxes[i].node->strap && boxes[i].node->id != 0)
                return act(MWUI_ACT_ACTIVATE, boxes[i].node->id, 0);
        break;
    }
    return act(MWUI_ACT_NONE, 0, 0);
}

MwuiAction mwui_nav_input(MwuiNav *nav, const MwuiBox *boxes, int count, MwuiInput input, float x, float y)
{
    if (!nav || !boxes || count <= 0)
        return act(MWUI_ACT_NONE, 0, 0);
    return told(nav, boxes, count, answer(nav, boxes, count, input, x, y));
}
