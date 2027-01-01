/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input of a declarative menu. See mwui_input.h. */
#include "mwui_input.h"

#include <math.h>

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
    nav->marked = 0;
    nav->pointing = false;
    nav->events = 0; /* a new screen owes no sound, whatever the storage held */
    nav->dragging = false;
    nav->swipe_id = 0;
    nav->hover = 0;
    nav->hover_at = (MoTechPointerPoint){0.0f, 0.0f};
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

/** How far, in design units, the pointer goes from where the row under it changed before it can change again. */
static constexpr float HOVER_SLACK = 1.0f;

/**
 * Focuses the row an event of the pointer acted on, which the pointer is then on.
 * @param nav the navigation
 * @param id the row id
 */
static void press_on(MwuiNav *nav, int id)
{
    focus_to(nav, id);
    nav->hover = id;
}

/**
 * Puts the pointer on the row a wheel turned, which takes the focus when it is a plain one and the wheel does not scroll the page.
 * @param nav the navigation
 * @param id the row id
 * @param focuses true for a row that takes the focus from the pointer
 */
static void wheel_on(MwuiNav *nav, int id, bool focuses)
{
    nav->hover = id;
    if (focuses)
        focus_to(nav, id);
}

/**
 * Follows a move of the pointer. Coming onto a row is heard, leaving every row is not, and the focus stays on the row left.
 * @param nav the navigation
 * @param id the row under the pointer, 0 for none
 * @param focuses true for a row that takes the focus from the pointer
 * @param event the event, which counts when it is a move
 * @param scale window pixels per design unit
 * @return true when the focus moved to id
 */
static bool hover_to(MwuiNav *nav, int id, bool focuses, const MoTechPointerEvent *event, float scale)
{
    if (event->kind != MOTECH_POINTER_MOVE)
        return false;
    const MoTechPointerPoint at = event->point;
    if (id != nav->hover) {
        const float slack = HOVER_SLACK * scale;
        if (fabsf(at.x - nav->hover_at.x) < slack && fabsf(at.y - nav->hover_at.y) < slack)
            return false;
        nav->hover = id;
        nav->hover_at = at;
        if (id != 0)
            nav->events = (int)((unsigned)nav->events | (unsigned)MWUI_EVENT_MOVE_SOUND);
    }
    if (!focuses || id == nav->focus)
        return false;
    /* A screen may put its cursor back where it was. The pointer takes the focus again with no second sound. */
    nav->focus = id;
    return true;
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
 * Tells whether a wheel turns a row.
 * @param box the box of the row, or NULL for none
 * @return true for a slider, a choice, a tab selector or a row that takes wheels
 */
static bool takes_wheel(const MwuiBox *box)
{
    if (!box)
        return false;
    switch ((int)box->node->kind) {
    case MWUI_SLIDER:
    case MWUI_CHOICE:
    case MWUI_TABS:
        return true;
    default:
        return box->node->wheels != 0;
    }
}

/**
 * Tells how a row takes the pointer and a press.
 * @param boxes the solved boxes
 * @param count the box count
 * @param id the row id
 * @return its MwuiPress, the plain one for an id with no focusable box
 */
static MwuiPress press_of(const MwuiBox *boxes, int count, int id)
{
    const MwuiBox *b = find(boxes, count, id);
    return b ? b->node->press : MWUI_PRESS_FOCUSES;
}

/**
 * Tells whether the pointer moves the focus to a row by coming onto it.
 * @param boxes the solved boxes
 * @param count the box count
 * @param id the row id, 0 for none
 * @return true for a plain row, false for one that picks or keeps and for none
 */
static bool takes_focus(const MwuiBox *boxes, int count, int id)
{
    return id != 0 && press_of(boxes, count, id) == MWUI_PRESS_FOCUSES;
}

/**
 * Answers a press on a row.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param id the row id
 * @return FOCUS for a row that is only picked by it, else ACTIVATE
 */
static MwuiAction click_on(MwuiNav *nav, const MwuiBox *boxes, int count, int id)
{
    const MwuiPress press = press_of(boxes, count, id);
    const bool picked = press == MWUI_PRESS_PICKS && id != nav->focus;
    nav->hover = id;
    if (press != MWUI_PRESS_KEEPS)
        focus_to(nav, id);
    return act(picked ? MWUI_ACT_FOCUS : MWUI_ACT_ACTIVATE, id, 0);
}

void mwui_nav_follow(MwuiNav *nav, const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale)
{
    const int id = nav->pointing ? mwui_target_at(boxes, count, theme, scale, nav->x, nav->y).id : 0;
    nav->marked = takes_focus(boxes, count, id) ? 0 : id;
}

void mwui_nav_rest(MwuiNav *nav)
{
    if (!nav)
        return;
    nav->pointing = false;
    nav->marked = 0;
    nav->hover = 0;
}

/**
 * Keeps where an event of the pointer stands and marks the row there.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param event the event
 * @param id the row the event is on, 0 for none
 */
static void point_at(MwuiNav *nav, const MwuiBox *boxes, int count, const MoTechPointerEvent *event, int id)
{
    nav->pointing = true;
    nav->x = event->point.x;
    nav->y = event->point.y;
    nav->marked = takes_focus(boxes, count, id) ? 0 : id;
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
    if (node->say == MWUI_SAY_SHIFT)
        return 0;
    if (kind == MWUI_ACT_ADJUST || kind == MWUI_ACT_LEVEL) {
        if (slider)
            return node->say == MWUI_SAY_LEVEL ? MWUI_EVENT_LEVEL : 0;
        return MWUI_EVENT_TURN;
    }
    if (kind != MWUI_ACT_ACTIVATE || slider)
        return 0;
    switch ((int)node->say) {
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

/**
 * Finds the pointer box of a row.
 * @param solved the pointer boxes
 * @param count the count of them
 * @param id the row id
 * @return the box, or NULL for an id with none
 */
static const MoTechPointerBox *solved_box(const MoTechPointerBox *solved, int count, int id)
{
    for (int i = 0; id > 0 && i < count; i++)
        if (solved[i].id == (uint32_t)id)
            return &solved[i];
    return NULL;
}

/**
 * Holds a value inside a stretch that has its first edge and not its last one.
 * @param value the value
 * @param from the first edge
 * @param length the length of the stretch
 * @return the value, or the nearest one inside
 */
static float hold_inside(float value, float from, float length)
{
    const float end = from + length;
    return fmaxf(fminf(value, nextafterf(end, from)), from);
}

/**
 * Moves the point of an event onto the row that takes it, so a pointer in a gap or just past an edge counts as on the row, and
 * a press just beside a track as on its end.
 * @param box the pointer box of the row
 * @param part the part of the row the event is on
 * @param event the event, whose point moves
 */
static void aim(const MoTechPointerBox *box, MwuiPart part, MoTechPointerEvent *event)
{
    const float x = event->point.x;
    event->point.x = hold_inside(x, box->rect.x, box->rect.w);
    event->point.y = hold_inside(event->point.y, box->rect.y, box->rect.h);
    if (part == MWUI_PART_TRACK && event->kind == MOTECH_POINTER_PRESS)
        event->point.x = hold_inside(x, box->track.x, box->track.w);
}

/**
 * Tells whether a press stands on the name of a choice that leads, left of the room of its value.
 * @param boxes the solved boxes
 * @param count the box count
 * @param theme the theme
 * @param scale window pixels per design unit
 * @param id the row
 * @param at the press
 * @return true for such a press
 */
static bool on_name(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, int id, MoTechPointerPoint at)
{
    const MwuiBox *row = find(boxes, count, id);
    if (!row || !row->node->leads || !theme)
        return false;
    return at.x < row->rect.x1 - mwui_slider_track(theme, scale, row->rect.x1 - row->rect.x0);
}

/**
 * Answers a primary press on a choice or tab selector by the part it lands on.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param theme the theme
 * @param scale window pixels per design unit
 * @param on the row and the part of it that is pressed
 * @param at the pressed point, on the row or near it
 * @return the action
 */
static MwuiAction press_selector(MwuiNav *nav, const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, MwuiTarget on,
                                 MoTechPointerPoint at)
{
    const int id = on.id;
    if (on.part == MWUI_PART_PICK || on_name(boxes, count, theme, scale, id, at))
        return click_on(nav, boxes, count, id);
    const bool moves = id != nav->focus;
    press_on(nav, id);
    if (on.part == MWUI_PART_GAP)
        return act(moves ? MWUI_ACT_FOCUS : MWUI_ACT_NONE, id, 0);
    return act(MWUI_ACT_ADJUST, id, on.part == MWUI_PART_BACK ? -1 : 1);
}

/**
 * Follows the drag of a slider: a press that set a level starts it, and any other press, the release or a lost slider ends it.
 * @param nav the navigation
 * @param event the event
 * @param gesture what the event made
 * @param status the status of the step
 */
static void follow_drag(MwuiNav *nav, const MoTechPointerEvent *event, MoTechPointerGestureKind gesture, int status)
{
    const bool let_go = event->kind == MOTECH_POINTER_RELEASE && event->button == MOTECH_POINTER_PRIMARY;
    if (event->kind == MOTECH_POINTER_PRESS)
        nav->dragging = status == MOTECH_OK && gesture == MOTECH_GESTURE_SET_LEVEL;
    else if (let_go || status == MOTECH_ERR_NOT_FOUND)
        nav->dragging = false;
}

/**
 * Steps the pointer stream with the event on the row that takes it. The stream sees that row alone, so no other one that lies there
 * can take the event from it.
 * @param nav the navigation
 * @param solved the pointer boxes of the page
 * @param count the count of them
 * @param on the row and the part of it the event is on
 * @param event the event
 * @param gesture receives what the event made
 * @return the status of motech_pointer_step
 */
static int step_pointer(MwuiNav *nav, const MoTechPointerBox *solved, int count, MwuiTarget on, const MoTechPointerEvent *event,
                        MoTechPointerGesture *gesture)
{
    MoTechPointerEvent aimed = *event;
    /* A drag follows its slider wherever the pointer goes. */
    const bool follows = nav->dragging && event->kind == MOTECH_POINTER_MOVE;
    const MoTechPointerBox *seen = solved;
    size_t boxes = (size_t)count;
    if (!follows) {
        seen = solved_box(solved, count, on.id);
        boxes = seen ? 1 : 0;
    }
    if (seen && !follows && event->kind != MOTECH_POINTER_BACK)
        aim(seen, on.part, &aimed);
    const int status = motech_pointer_step(&nav->pointer, seen, boxes, &aimed, gesture);
    if (status == MOTECH_OK || status == MOTECH_ERR_NOT_FOUND)
        follow_drag(nav, event, gesture->kind, status);
    return status;
}

/**
 * Reads a swipe out of the pointer stream. A press on a button that swipes starts one. Until it is let go, moves hover nothing
 * and each stretch as long as the button is wide answers one turn. A press that answered a turn presses nothing.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param id the row the event is on, 0 for none
 * @param event the event
 * @param out receives the turn, unchanged for none
 * @return true for an event the swipe took, which the pointer stream does not see
 */
static bool follow_swipe(MwuiNav *nav, const MwuiBox *boxes, int count, int id, const MoTechPointerEvent *event, MwuiAction *out)
{
    const bool primary = event->button == MOTECH_POINTER_PRIMARY;
    if (event->kind == MOTECH_POINTER_PRESS && primary) {
        const MwuiBox *box = find(boxes, count, id);
        nav->swipe_id = box && box->node->swipes ? box->node->id : 0;
        nav->swipe_from = event->point.x;
        nav->swipe_step = box ? box->rect.x1 - box->rect.x0 : 0.0f;
        nav->swiped = false;
        return false;
    }
    const bool move = event->kind == MOTECH_POINTER_MOVE;
    const bool release = event->kind == MOTECH_POINTER_RELEASE && primary;
    const bool other = !move && !release;
    if (nav->swipe_id == 0 || other)
        return false;
    const float travel = event->point.x - nav->swipe_from;
    if (nav->swipe_step > 0.0f && fabsf(travel) >= nav->swipe_step) {
        const int way = travel > 0.0f ? 1 : -1;
        nav->swipe_from += (float)way * nav->swipe_step;
        nav->swiped = true;
        *out = act(MWUI_ACT_ADJUST, nav->swipe_id, way);
    }
    if (move)
        return true;
    nav->swipe_id = 0;
    if (nav->swiped)
        nav->pointer.pressed = false;
    return nav->swiped;
}

/**
 * Gives the level a press or drag sets. One past the end was moved onto the track, a hair short of the end it means.
 * @param slider the pointer box of the slider
 * @param x the x of the event
 * @param fraction the fraction of the track the step answered
 * @return the level, 0 to 1
 */
static float level_of(const MoTechPointerBox *slider, float x, float fraction)
{
    return slider && x >= slider->track.x + slider->track.w ? 1.0f : fraction;
}

/**
 * Tells whether left and right change the value of a kind of node.
 * @param kind the kind
 * @return true for one they change
 */
static bool takes_sides(MwuiKind kind)
{
    return kind == MWUI_SLIDER || kind == MWUI_CHOICE || kind == MWUI_TABS;
}

/**
 * Answers a secondary press: it turns the choice or tab selector under the pointer back, counts as the arrow back on a button that
 * names one, and goes back from anywhere else. On a right arrow, which points on, it does nothing, save on the one of a quiet choice.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param on the row and the part of it the pointer is on
 * @return the action
 */
static MwuiAction secondary_on(MwuiNav *nav, const MwuiBox *boxes, int count, MwuiTarget on)
{
    const MwuiBox *row = find(boxes, count, on.id);
    if (!row)
        return act(MWUI_ACT_BACK, 0, 0);
    if (on.part == MWUI_PART_ON && !row->node->quiet)
        return act(MWUI_ACT_NONE, 0, 0);
    if (row->node->kind == MWUI_BUTTON && row->node->turns_back != 0) {
        row = find(boxes, count, row->node->turns_back);
        if (!row || row->node->disabled)
            return act(MWUI_ACT_NONE, 0, 0);
        if (row->node->kind == MWUI_BUTTON)
            return click_on(nav, boxes, count, row->node->id);
    }
    if (row->node->kind != MWUI_CHOICE && row->node->kind != MWUI_TABS)
        return act(MWUI_ACT_BACK, 0, 0);
    press_on(nav, row->node->id);
    return act(MWUI_ACT_ADJUST, row->node->id, -1);
}

/**
 * Answers the gesture a pointer event made.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param theme the theme
 * @param scale window pixels per design unit
 * @param solved the pointer boxes of them
 * @param solved_count the count of those
 * @param on the row and the part of it the event is on
 * @param event the event
 * @param gesture what the event made
 * @param out receives the action, unchanged for none
 */
static void answer_gesture(MwuiNav *nav, const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale,
                           const MoTechPointerBox *solved, int solved_count, MwuiTarget on, const MoTechPointerEvent *event,
                           const MoTechPointerGesture *gesture, MwuiAction *out)
{
    const int id = (int)gesture->id;
    const bool focuses = takes_focus(boxes, count, id);
    switch (gesture->kind) {
    case MOTECH_GESTURE_NONE: /* id is 0: a move that left every row */
    case MOTECH_GESTURE_HOVER:
        if (hover_to(nav, id, focuses, event, scale))
            *out = (MwuiAction){.kind = MWUI_ACT_FOCUS, .id = id, .hovers = true};
        break;
    case MOTECH_GESTURE_ACTIVATE:
        *out = click_on(nav, boxes, count, id);
        break;
    case MOTECH_GESTURE_SET_LEVEL:
        press_on(nav, id);
        *out = act(MWUI_ACT_LEVEL, id, 0);
        out->level = level_of(solved_box(solved, solved_count, id), event->point.x, gesture->fraction);
        break;
    case MOTECH_GESTURE_TURN:
        *out = press_selector(nav, boxes, count, theme, scale, on, event->point);
        break;
    case MOTECH_GESTURE_WHEEL_TURN: {
        const bool turns = takes_wheel(find(boxes, count, id));
        /* Over any other row of an upright page the wheel scrolls the page under the pointer, so the cursor stays. */
        const bool moves = turns || boxes[0].node->scrolls != MWUI_SCROLLS_UPRIGHT;
        wheel_on(nav, id, focuses && moves);
        if (turns)
            *out = act(MWUI_ACT_ADJUST, id, gesture->turn);
        break;
    }
    case MOTECH_GESTURE_BACK:
        *out = secondary_on(nav, boxes, count, on);
        break;
    }
}

/**
 * Tells whether an event is a press that closes the panel that holds the pointer: a primary one off every row of it.
 * @param boxes the solved boxes
 * @param count the box count
 * @param event the event
 * @param id the row under the pointer, 0 for none
 * @return true for one
 */
static bool leaves_panel(const MwuiBox *boxes, int count, const MoTechPointerEvent *event, int id)
{
    const bool presses = event->kind == MOTECH_POINTER_PRESS && event->button == MOTECH_POINTER_PRIMARY;
    return presses && id == 0 && mwui_pointer_holder(boxes, count) >= 0;
}

/**
 * Tells whether an event is a wheel that scrolls the page: one between the rows of a page that scrolls sideways, and one anywhere on
 * an upright page but over a row that takes the wheel for itself. Under a panel that holds the pointer no page scrolls.
 * @param boxes the solved boxes, the root of the page first
 * @param count the box count
 * @param event the event
 * @param id the row under the pointer, 0 for none
 * @return true for one
 */
static bool scrolls_page(const MwuiBox *boxes, int count, const MoTechPointerEvent *event, int id)
{
    const MwuiNode *page = boxes[0].node;
    if (event->kind != MOTECH_POINTER_WHEEL || event->wheel == 0)
        return false;
    if (mwui_pointer_holder(boxes, count) >= 0)
        return false;
    if (page->scrolls == MWUI_SCROLLS_UPRIGHT)
        return !takes_wheel(find(boxes, count, id));
    return page->scrolls == MWUI_SCROLLS_SIDEWAYS && id == 0;
}

int mwui_nav_pointer(MwuiNav *nav, const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale,
                     const MoTechPointerEvent *event, MwuiAction *out)
{
    if (out)
        *out = act(MWUI_ACT_NONE, 0, 0);
    const bool no_page = !nav || !boxes || !theme;
    const bool no_stream = !event || !out;
    const bool bad_count = count <= 0 || count > MWUI_POINTER_MAX_BOXES;
    if (no_page || no_stream || bad_count)
        return MOTECH_ERR_INVALID;
    MoTechPointerBox solved[MWUI_POINTER_MAX_BOXES];
    const int n = mwui_pointer_boxes(boxes, count, theme, scale, solved, MWUI_POINTER_MAX_BOXES);
    if (n < 0)
        return MOTECH_ERR_INVALID;
    const MwuiTarget on = mwui_target_at(boxes, count, theme, scale, event->point.x, event->point.y);
    if (follow_swipe(nav, boxes, count, on.id, event, out)) {
        *out = told(nav, boxes, count, *out);
        return MOTECH_OK;
    }
    MoTechPointerGesture gesture = {0};
    const int status = step_pointer(nav, solved, n, on, event, &gesture);
    if (status != MOTECH_OK)
        return status;
    point_at(nav, boxes, count, event, on.id);
    answer_gesture(nav, boxes, count, theme, scale, solved, n, on, event, &gesture, out);
    if (leaves_panel(boxes, count, event, on.id))
        *out = act(MWUI_ACT_BACK, 0, 0);
    if (scrolls_page(boxes, count, event, (int)gesture.id))
        *out = act(MWUI_ACT_PAGE, nav->focus, event->wheel > 0 ? -1 : 1);
    *out = told(nav, boxes, count, *out);
    return MOTECH_OK;
}

/**
 * Gives a focus that is on no row to the first focusable one. No row was lit, so an accept only shows where it would land.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param input the input
 * @param shown receives the answer to such an accept
 * @return true when the input is answered by that
 */
static bool light_first(MwuiNav *nav, const MwuiBox *boxes, int count, MwuiInput input, MwuiAction *shown)
{
    if (find(boxes, count, nav->focus))
        return false;
    const int first = mwui_focus_first(boxes, count);
    if (input != MWUI_IN_ACCEPT) {
        nav->focus = first;
        return false;
    }
    focus_to(nav, first);
    *shown = act(first != 0 ? MWUI_ACT_FOCUS : MWUI_ACT_NONE, first, 0);
    return true;
}

/**
 * Tells whether an input changes the value of the focused node and does not move the focus.
 * @param focused the focused box, or null
 * @param input the input
 * @return true for one that changes it
 */
static bool adjusts(const MwuiBox *focused, MwuiInput input)
{
    const bool sideways = input == MWUI_IN_LEFT || input == MWUI_IN_RIGHT;
    return sideways && focused && takes_sides(focused->node->kind);
}

/**
 * Gives the direction of a directional input.
 * @param input left, right, up or down
 * @return the direction
 */
static MwuiDir direction_of(MwuiInput input)
{
    if (input == MWUI_IN_UP)
        return MWUI_DIR_UP;
    if (input == MWUI_IN_DOWN)
        return MWUI_DIR_DOWN;
    return input == MWUI_IN_LEFT ? MWUI_DIR_LEFT : MWUI_DIR_RIGHT;
}

/**
 * Moves the focus one step.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param input the directional input
 * @return the action
 */
static MwuiAction step_focus(MwuiNav *nav, const MwuiBox *boxes, int count, MwuiInput input)
{
    const int next = mwui_focus_step(boxes, count, nav->focus, direction_of(input));
    if (next == nav->focus)
        return act(MWUI_ACT_NONE, nav->focus, 0);
    focus_to(nav, next);
    nav->hover = 0; /* the pointer comes onto a row again when it next moves */
    return act(MWUI_ACT_FOCUS, next, 0);
}

/**
 * Focuses what a moving pointer is over.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param id the row under the pointer, 0 for none
 * @return the action
 */
static MwuiAction move_over(MwuiNav *nav, const MwuiBox *boxes, int count, int id)
{
    if (id == nav->focus || !takes_focus(boxes, count, id))
        return act(MWUI_ACT_NONE, nav->focus, 0);
    focus_to(nav, id);
    return (MwuiAction){.kind = MWUI_ACT_FOCUS, .id = id, .hovers = true};
}

/**
 * Presses what the pointer is over.
 * @param nav the navigation
 * @param boxes the solved boxes
 * @param count the box count
 * @param id the row under the pointer, 0 for none
 * @return the action
 */
static MwuiAction press_over(MwuiNav *nav, const MwuiBox *boxes, int count, int id)
{
    if (id == 0)
        return act(MWUI_ACT_NONE, nav->focus, 0);
    return click_on(nav, boxes, count, id);
}

/**
 * Presses the first button of a strap.
 * @param boxes the solved boxes
 * @param count the box count
 * @return the action, none without one
 */
static MwuiAction press_strap(const MwuiBox *boxes, int count)
{
    for (int i = 0; i < count; i++)
        if (boxes[i].focusable && boxes[i].node->strap && boxes[i].node->id != 0)
            return act(MWUI_ACT_ACTIVATE, boxes[i].node->id, 0);
    return act(MWUI_ACT_NONE, 0, 0);
}

/**
 * Shifts a page that scrolls sideways.
 * @param nav the navigation
 * @param boxes the solved boxes, the root of the page first
 * @param input the previous or the next page
 * @return the action, none on any other page
 */
static MwuiAction turn_page(const MwuiNav *nav, const MwuiBox *boxes, MwuiInput input)
{
    const int way = input == MWUI_IN_NEXT_PAGE ? 1 : -1;
    return boxes[0].node->scrolls == MWUI_SCROLLS_SIDEWAYS ? act(MWUI_ACT_PAGE, nav->focus, way) : act(MWUI_ACT_NONE, 0, 0);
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
    MwuiAction shown;
    if (light_first(nav, boxes, count, input, &shown))
        return shown;
    const MwuiBox *focused = find(boxes, count, nav->focus);
    if (adjusts(focused, input))
        return act(MWUI_ACT_ADJUST, nav->focus, input == MWUI_IN_LEFT ? -1 : 1);
    switch ((int)input) {
    case MWUI_IN_LEFT:
    case MWUI_IN_RIGHT:
    case MWUI_IN_UP:
    case MWUI_IN_DOWN:
        return step_focus(nav, boxes, count, input);
    case MWUI_IN_ACCEPT:
        return nav->focus != 0 ? act(MWUI_ACT_ACTIVATE, nav->focus, 0) : act(MWUI_ACT_NONE, 0, 0);
    case MWUI_IN_BACK:
        return act(MWUI_ACT_BACK, 0, 0);
    case MWUI_IN_POINTER_MOVE:
        return move_over(nav, boxes, count, mwui_hit(boxes, count, x, y));
    case MWUI_IN_POINTER_PRESS:
        return press_over(nav, boxes, count, mwui_hit(boxes, count, x, y));
    case MWUI_IN_OPTIONS:
        return press_strap(boxes, count);
    default:
        return turn_page(nav, boxes, input);
    }
}

MwuiAction mwui_nav_input(MwuiNav *nav, const MwuiBox *boxes, int count, MwuiInput input, float x, float y)
{
    if (!nav || !boxes || count <= 0)
        return act(MWUI_ACT_NONE, 0, 0);
    nav->pointing = false; /* a key or a pad moves on from the focus, and the pointer marks nothing until it moves again */
    nav->marked = 0;
    return told(nav, boxes, count, answer(nav, boxes, count, input, x, y));
}
