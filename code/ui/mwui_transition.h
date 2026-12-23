/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one menu lifecycle of the declarative menu: CLOSED, OPENING, OPEN and CLOSING, with the cartridge's own open and
 * close curves and timings. A screen change is the cartridge's own: a close, a hold and an open, queued by the scene.
 *
 * Pure C, no SDL, no GL, no clock. The caller steps it once per menu tick, the built cartridge frame the cartridge's
 * frontend update runs on (two retraces, thirty a second), and reads the two fractions it answers to scale the panel.
 *
 * The curves are the cartridge's fade widget (SmpFade_CreateFadeWidget, Smp_UpdateFadeProgress). A panel has a width
 * fraction x and a height fraction y. Opening grows x from 0 to 1 by a third a tick (3 ticks), then grows y from 0.05 by a
 * third a tick past 1 (3 ticks, the last lands on 1.2), then settles y at 1 (1 tick): 7 ticks. Closing shrinks y from 1 by
 * a third a tick to 0.05 (3 ticks), then x from 1 to 0 by a third a tick (3 ticks), then ends (1 tick): 7 ticks. The sound
 * of an opening is 3703 and of a closing 3702 (SmpSlider_SetTransitionMode). A closing that starts mid way continues from
 * where the panel stands, and so does an opening, so a reversal never jumps. */
#ifndef MWUI_TRANSITION_H
#define MWUI_TRANSITION_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { MWUI_CLOSED = 0, MWUI_OPENING, MWUI_OPEN, MWUI_CLOSING } MwuiLifecycle;

/* Sound ids the cartridge plays at the start of an opening and of a closing. */
enum { MWUI_SOUND_OPEN = 3703, MWUI_SOUND_CLOSE = 3702 };

/* Ticks of a whole opening and of a whole closing, each tick one built cartridge frame. */
enum { MWUI_OPEN_TICKS = 7, MWUI_CLOSE_TICKS = 7 };

/* The cue of a list cursor move (SmpButton_SelectNextListEntry) and of a screen leaving the stack (SmpButton focus tick). */
enum { MWUI_SOUND_MOVE = 3713, MWUI_SOUND_LEAVE = 3700 };

/* Built frames a screen change holds between the end of the close and the start of the open. The cartridge's title button
 * screen waits the cell's transitionDuration frames in mode 3 of the slider before it switches
 * (Menu_UpdateTitleButtonScreen, transitionTimer re armed from transitionDuration). 2 is the plan's start value, to be
 * replaced by the archive cell's own number. */
enum { MWUI_SWITCH_HOLD_TICKS = 2 };

/* The bits a step and a request answer. MOVE_SOUND is raised by the input when the focus moves to another id. */
enum {
    MWUI_EVENT_OPEN_SOUND = 1,
    MWUI_EVENT_CLOSE_SOUND = 2,
    MWUI_EVENT_OPENED = 4,
    MWUI_EVENT_CLOSED = 8,
    MWUI_EVENT_MOVE_SOUND = 16
};

typedef struct {
    MwuiLifecycle state;
    float x, y; /* the width and height fractions of the panel, y reaches 1.2 for one tick of an opening */
} MwuiTransition;

/* A closed panel of no extent. */
void mwui_transition_init(MwuiTransition *t);

/* An open panel at full extent, for a screen that is simply there. */
void mwui_transition_show(MwuiTransition *t);

/* Starts an opening from where the panel stands. Answers MWUI_EVENT_OPEN_SOUND when it started one, 0 when the panel is
 * already opening or open. */
int mwui_transition_open(MwuiTransition *t);

/* Starts a closing from where the panel stands. Answers MWUI_EVENT_CLOSE_SOUND when it started one, 0 when the panel is
 * already closing or closed. */
int mwui_transition_close(MwuiTransition *t);

/* One menu tick. Answers MWUI_EVENT_OPENED on the tick an opening ends and MWUI_EVENT_CLOSED on the tick a closing ends. */
int mwui_transition_step(MwuiTransition *t);

/* The panel a render draws between two menu ticks: the state of the newest tick with the width and height fractions
 * blended from the tick before at phase, 0 for the tick before and 1 for the newest. A phase outside 0 to 1 or not a
 * number is clamped. Pure, so any render rate sees the same continuous curve and the menu never steps faster than its
 * ticks. */
MwuiTransition mwui_transition_at(const MwuiTransition *before, const MwuiTransition *now, double phase);

/* Whether the panel draws at all: any state but CLOSED. */
int mwui_transition_visible(const MwuiTransition *t);

#ifdef __cplusplus
}
#endif

#endif
