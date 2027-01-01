/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input of a declarative menu: one translator from a menu input (a direction, accept, back or the pointer) to the one
 * action the screen's code acts on, over the solved boxes of its tree. It holds the focus and nothing else. The mod maps
 * the node id of an action to what the cartridge's own handler runs today, so saves, sounds and page switches stay where
 * they are.
 *
 * Pure C, no SDL, no GL, no clock. It uses mwui_focus_step and mwui_hit of mwui_menu.h. */
#ifndef MWUI_INPUT_H
#define MWUI_INPUT_H

#include "motech/pointer.h"
#include "mwui_menu.h"
#include "menu_transition.h"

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
    MWUI_IN_POINTER_PRESS,
    MWUI_IN_OPTIONS, /* presses the button on the strap of the page and leaves the focus where it is */
    MWUI_IN_PREV_PAGE, /* shifts a page that scrolls sideways, and leaves the focus where it is */
    MWUI_IN_NEXT_PAGE
} MwuiInput;

typedef enum {
    MWUI_ACT_NONE = 0,
    MWUI_ACT_FOCUS,    /* the focus moved to id */
    MWUI_ACT_ACTIVATE, /* id was accepted or pressed */
    MWUI_ACT_ADJUST,   /* the slider, choice or tab id turned by delta, -1 or 1 */
    MWUI_ACT_BACK,     /* the screen was asked to go back */
    MWUI_ACT_LEVEL,    /* the pointer set the slider id to level, 0 to 1. Only mwui_nav_pointer answers it */
    MWUI_ACT_PAGE      /* the previous page, delta -1, or the next one, 1, of a page that scrolls sideways, and the rows above or
                          under those that show of an upright one */
} MwuiActionKind;

typedef struct {
    MwuiActionKind kind;
    int id;
    int delta;
    float level; /* MWUI_ACT_LEVEL only, else 0 */
    int seat;    /* the zero based seat the input came from, 0 for the keyboard and the pointer */
    bool hovers; /* MWUI_ACT_FOCUS only: the pointer came onto the row, and no step and no press moved the focus */
} MwuiAction;

typedef struct {
    int focus; /* the id of the focused button or slider, 0 for none */
    int marked; /* the id of the row the pointer marks and does not focus (MwuiPress), 0 for none */
    bool pointing;  /* the pointer gave the last input, and x and y are where it stands in the target of the boxes */
    float x, y;
    MoTechPointerState pointer; /* the pointer stream of the screen: zero is a fresh stream */
    int events;                 /* the MWUI_EVENT_* bits of a focus that moved and of what a row counts as, until taken */
    bool dragging;              /* a press set a slider and has not let go yet */
    int swipe_id;              /* the button that swipes under a press not let go yet, 0 for none */
    float swipe_from;           /* the x the next answer of that swipe is counted from */
    float swipe_step;           /* how far from there it is */
    bool swiped;                /* that press answered a turn, so letting it go presses nothing */
    int hover;                  /* the row the pointer is on, 0 off every row or after a direction moved the focus */
    MoTechPointerPoint hover_at; /* where the pointer was when that row last changed */
} MwuiNav;

/* Answers the events the input raised since the last call and clears them. */
int mwui_nav_take_events(MwuiNav *nav);

/* Most boxes mwui_nav_pointer reads. */
enum { MWUI_POINTER_MAX_BOXES = MWUI_HIT_MAX_BOXES };

/* Finds the row under the pointer again, after the rows moved under it. A keyboard or a pad marks no row. */
void mwui_nav_follow(MwuiNav *nav, const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale);

/* Drops the pointer, for a pad that took over from it: no row is marked, and the row under a resting pointer takes the focus
 * again only when the pointer moves. A null nav does nothing. */
void mwui_nav_rest(MwuiNav *nav);

/* Focuses the first focusable box, or none when there is none. */
void mwui_nav_init(MwuiNav *nav, const MwuiBox *boxes, int count);

/* Applies one input. (x, y) is the pointer in window pixels and is read for the pointer inputs only. Left and right on a
 * focused slider adjust it by one step and leave the focus. Left and right elsewhere, and up and down, move the focus to the
 * nearest focusable box that way and answer NONE at the edge. A pointer press on nothing answers NONE. A focus that is no
 * longer in the tree is replaced by the first focusable box before the input is read, and an accept then shows that focus and
 * activates nothing. A press on a row does what its MwuiPress says. A focus that moves to another id, by
 * a direction or by the pointer, raises MWUI_EVENT_MOVE_SOUND in nav->events once, and an input that leaves the id as it
 * is raises none. A press or a turn raises the one bit MwuiSay gives it, or none. */
MwuiAction mwui_nav_input(MwuiNav *nav, const MwuiBox *boxes, int count, MwuiInput input, float x, float y);

/* The one pointer grammar of every widget, over motech_pointer_step. event is one MoTech pointer event whose point is
 * already in the target of the boxes. mwui_target_at alone names the row and the part of it an event is on. Hover focuses the focusable row under the pointer and answers FOCUS when the focus
 * moved. Over empty space the last row keeps the focus. A move that comes onto a row raises MWUI_EVENT_MOVE_SOUND once, also a
 * row the pointer left and came back to and one that already had the focus. A move within one design unit of the point where the
 * row under the pointer last changed sounds nothing and focuses nothing, so a shaking hand on an edge is not heard twice. A row
 * that picks or keeps, as MwuiPress says, is marked in nav->marked and leaves the focus alone, and a click on a row that picks
 * and is not focused answers FOCUS. A primary press and release on one button or text entry row focuses it and answers ACTIVATE. A press or drag on
 * the track of a slider focuses it and answers LEVEL with the fraction of the track, and a press just beside the track sets the
 * end it is next to. A press on a choice or tab row focuses it and answers by its MwuiPart: ADJUST by minus one on the left arrow
 * and by one on the right arrow. Between them a row that is stepped through answers ADJUST by one, and one that picks answers ACTIVATE
 * on its words and its graphic and turns nothing beside them. A wheel over a slider, choice or tab row focuses it
 * and answers ADJUST by the sign of the wheel, a wheel over a button that takes wheels answers ADJUST too, and over any other
 * row it answers NONE, but for a page that scrolls upright, which answers PAGE. A secondary press on a choice or tab row focuses it
 * and answers ADJUST by minus one, save on its right arrow, where it answers NONE and changes nothing. On a button that names one in
 * turns_back it answers for that one, and off those rows it answers BACK. A choice that is quiet turns back on its right arrow too. While a
 * panel holds the pointer (MwuiNode.holds) a primary press off its rows answers BACK as well, its release then presses nothing, and a wheel
 * off them scrolls nothing. Every serial is consumed once.
 *
 * theme and scale give the track of a slider: the right edge of its row less the padding, slider_w wide, all in the
 * target's pixels. The answer is written to *out, NONE when the event made no action.
 *
 * Returns MOTECH_OK, MOTECH_ERR_INVALID for a null argument, a scale not above zero, more than MWUI_POINTER_MAX_BOXES boxes
 * or a refusal of motech_pointer_step for the event, and MOTECH_ERR_EXISTS for a serial already consumed. *out is NONE on a
 * refusal. A stream whose dragged slider left the tree answers MOTECH_ERR_NOT_FOUND. */
int mwui_nav_pointer(MwuiNav *nav, const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale,
                     const MoTechPointerEvent *event, MwuiAction *out);

#ifdef __cplusplus
}
#endif

#endif
