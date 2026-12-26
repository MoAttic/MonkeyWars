/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The motion of a menu layer: a MoTech page (motech/ui.h) driven by seconds, and the poses its progress draws.
 *
 * Pure C, no SDL, no GL, no clock. The caller steps it once per menu tick, the built cartridge frame the cartridge's
 * frontend update runs on (two retraces, thirty a second). The page holds only the phase and the progress, so a render at
 * any rate blends two ticks, and a close or an open that starts mid way continues from the progress the page stands at.
 *
 * Four motions, one per kind of screen:
 *  EXPAND  a panel over the rock or the match. Opening grows the width over 2 ticks, then the height over 3 ticks past 1
 *          (it lands on 1.2), then settles in 1: 6 ticks. Closing runs the height down, then the width, in 6 ticks.
 *  UNFOLD  the same for a panel that lands on its size with no spring, as the main menu does: 5 ticks to open. Both are
 *          measured frame by frame on the original: a change of panels takes 24 frames at 60 a second, 26 with the spring.
 *  DOORS   the steel consoles of a cartridge page. They leave past the two sides of the screen in 4 ticks and come back in
 *          3, every tick by the same way, measured on a native capture.
 *  INSTANT a pause panel over the running match, which the cartridge puts up and takes down in one frame.
 */
#ifndef MWUI_TRANSITION_H
#define MWUI_TRANSITION_H

#include <stdbool.h>

#include "motech/ui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MWUI_MOTION_EXPAND = 0,
    MWUI_MOTION_UNFOLD,
    MWUI_MOTION_DOORS,
    MWUI_MOTION_INSTANT,
    MWUI_MOTION_COUNT
} MwuiMotion;

/* Sound ids the cartridge plays at the start of an opening and of a closing. */
enum { MWUI_SOUND_OPEN = 3703, MWUI_SOUND_CLOSE = 3702 };

/* The crackle of a pulse of static on a standing pane. */
enum { MWUI_SOUND_STATIC = 3701 };

/* Menu ticks of a whole motion, each one built cartridge frame. */
enum {
    MWUI_OPEN_TICKS = 6,
    MWUI_UNFOLD_TICKS = 5,
    MWUI_CLOSE_TICKS = 6,
    MWUI_DOOR_OPEN_TICKS = 3,
    MWUI_DOOR_CLOSE_TICKS = 4,
    MWUI_LATE_TICKS = 4, /* the late pictures of a page fade in over these, once its doors have shut */
    MWUI_ARENA_TICKS = 8 /* the glass of an empty bay clears over these, 16 frames of the original, once its arena stands */
};

/* The seconds of one menu tick. */
#define MWUI_TICK_SECONDS (1.0 / 30.0)

/* The cue of a list cursor move (SmpButton_SelectNextListEntry) and of a screen leaving the stack (SmpButton focus tick). */
enum { MWUI_SOUND_MOVE = 3713, MWUI_SOUND_LEAVE = 3700 };

/* Ticks a screen change holds between the end of a panel's closing and the start of the next opening. The original leaves
 * the rock bare for 2 of its frames: the one the closing ends on and this one. Doors and pause panels hold none. */
enum { MWUI_SWITCH_HOLD_TICKS = 1 };

/* The bits a step and a request answer. MOVE_SOUND is raised by the input when the focus moves to another id. */
enum {
    MWUI_EVENT_OPEN_SOUND = 1,
    MWUI_EVENT_CLOSE_SOUND = 2,
    MWUI_EVENT_OPENED = 4,
    MWUI_EVENT_CLOSED = 8,
    MWUI_EVENT_MOVE_SOUND = 16,
    MWUI_EVENT_STATIC_SOUND = 32
};

typedef struct {
    MoTechUiPage page;
    MwuiMotion motion;
    MoTechUiPhase reported; /* the last phase a step answered for */
} MwuiTransition;

/* What a render draws of a layer: the width and height fractions of its panels and how far its doors are in, 0 past the
 * sides of the screen and 1 at rest. */
typedef struct {
    float x, y;
    float doors;
    bool visible; /* any phase but closed */
    bool moving;  /* entering or leaving */
} MwuiPose;

/* A closed layer of a motion. MOTECH_ERR_INVALID for no transition or a motion out of range, which changes nothing. */
[[nodiscard]] int mwui_transition_init(MwuiTransition *t, MwuiMotion motion);

/* Stands an initialised transition open at full extent, for a screen that is simply there. It raises no event. */
void mwui_transition_show(MwuiTransition *t);

/* Starts an opening from where the layer stands. Answers MWUI_EVENT_OPEN_SOUND when it started one, 0 when the layer is
 * already opening or open. */
int mwui_transition_open(MwuiTransition *t);

/* Starts a closing from where the layer stands. Answers MWUI_EVENT_CLOSE_SOUND when it started one, 0 when the layer is
 * already closing or closed. */
int mwui_transition_close(MwuiTransition *t);

/* One menu tick. Answers MWUI_EVENT_OPENED on the first step that finds the layer open and MWUI_EVENT_CLOSED on the first
 * that finds it closed. */
int mwui_transition_step(MwuiTransition *t);

/* Ticks a screen change holds after this layer's closing. */
int mwui_transition_hold_ticks(const MwuiTransition *t);

/* The pose of the newest tick. */
MwuiPose mwui_transition_pose(const MwuiTransition *t);

/* The pose a render draws between two menu ticks: the newest tick with the fractions blended from the tick before at
 * phase, 0 for the tick before and 1 for the newest. A phase outside 0 to 1 or not a number is clamped. Pure, so any
 * render rate sees the same continuous curve. */
MwuiPose mwui_transition_at(const MwuiTransition *before, const MwuiTransition *now, double phase);

#ifdef __cplusplus
}
#endif

#endif
