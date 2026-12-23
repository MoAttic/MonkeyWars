/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one menu lifecycle of the declarative menu: CLOSED, OPENING, OPEN and CLOSING, with the cartridge's own open and
 * close curves and timings, and the atomic handoff between two screens that keeps a Back or an Exit from flickering.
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

/* The bits a step and a request answer. */
enum { MWUI_EVENT_OPEN_SOUND = 1, MWUI_EVENT_CLOSE_SOUND = 2, MWUI_EVENT_OPENED = 4, MWUI_EVENT_CLOSED = 8 };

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

/* The sweep of image 103 that covers a screen change: 13 frames, frame 12 first (solid) back to frame 0. */
enum { MWUI_SWEEP_IMAGE = 103, MWUI_SWEEP_FRAMES = 13 };

typedef struct {
    int frames_left;
} MwuiSweep;

void mwui_sweep_begin(MwuiSweep *s);

/* The frame of image 103 to draw this tick, 12 down to 0, or -1 when the sweep is not running. */
int mwui_sweep_step(MwuiSweep *s);

/* The handoff of one screen to the next under a sweep. begin starts the sweep and holds the outgoing screen at the extent
 * it has. The swap happens in the one step that draws the solid first frame, which covers the whole picture: the outgoing
 * screen is closed and the incoming one opens and takes its first tick in the same call, so no frame shows both screens
 * and none shows neither. The incoming screen then plays its own opening under the sweeping frames. */
typedef struct {
    MwuiSweep sweep;
    int swapped;
} MwuiHandoff;

void mwui_handoff_begin(MwuiHandoff *h);

/* One tick of a handoff. Answers the sweep frame to draw, or -1 when it is over. On the first tick it swaps from to to and
 * puts the events of the incoming opening in *events when that is not NULL. Both transitions step normally on the ticks
 * after, the caller calls mwui_transition_step on the incoming one. */
int mwui_handoff_step(MwuiHandoff *h, MwuiTransition *from, MwuiTransition *to, int *events);

#ifdef __cplusplus
}
#endif

#endif
