/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Menu motion measured on the original console game, as pure tables.
 *
 * Time is counted in menu ticks of 1/30 s, the rate the original draws its menus at. The tables hold the measured pose of
 * each tick, and the scene blends two ticks for a render between them. Tick 0 is the first picture a motion shows. Rows are the words and what stands on them: they scale about the centre of the picture,
 * width and height apart. There is no rotation, perspective or motion blur in any of these motions. */
#ifndef MENU_MOTION_H
#define MENU_MOTION_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How the glass of a pane moves. The rows of every pane follow one curve whatever the kind. */
typedef enum {
    MENU_GLASS_SPRING = 0, /* the glass springs with its rows */
    MENU_GLASS_CALM,       /* the glass stops at its size and leaves with its rows */
    MENU_GLASS_MAIN,       /* the main menu and New Game: the glass has its own measured rect both ways */
    MENU_GLASS_KINDS
} MenuGlassKind;

enum {
    MENU_ENTER_TICKS = 6,
    MENU_EXIT_TICKS = 5, /* pictures of a leaving pane; the next tick has nothing of it */
    MENU_DOOR_LEAD_TICKS = 2, /* the doors slide for this long past the sides of the picture before the first of them shows */
    MENU_DOOR_STEPS = 3,      /* the pictures of the doors on their way, the last with them shut */
    MENU_DOOR_ENTER_TICKS = MENU_DOOR_LEAD_TICKS + MENU_DOOR_STEPS, /* the slide sounds 4 ticks before the thud */
    MENU_DOOR_EXIT_TICKS = MENU_DOOR_STEPS, /* the last picture of parting doors has nothing of them */
    MENU_LATE_WAIT_TICKS = 7, /* 15 frames of the original pass after the doors shut ... */
    MENU_LATE_STEPS = 4       /* ... then the portraits come in by quarters, the last 22 frames after shut */
};

typedef struct {
    float x, y;
} MenuScale;

/* The edges of a pane of glass as fractions of its rect at rest: 0, 0, 1, 1 is the rest rect. */
typedef struct {
    float x0, y0, x1, y1;
} MenuGlass;

/* The scale of the rows at a tick. Entering: nothing before tick 0 and rest from the last tick on. Leaving: rest before
 * tick 0 and nothing from MENU_EXIT_TICKS on. */
MenuScale menu_rows(bool entering, int tick);

/* The glass of a pane of a kind at a tick, with the same ends as the rows. */
MenuGlass menu_glass(MenuGlassKind kind, bool entering, int tick);

/* How far out each side of the steel doors stands, as a share of their travel: 0 shut, 1 gone. */
float menu_door_offset(bool entering, int tick);

/* The alpha of the late pictures of a page, 0 to 1, at a count of ticks after its doors shut. */
float menu_late_alpha(int ticks_after_shut);

/* The faint yellow band that rises through the glass of a standing main or calm pane, as a CRT refresh does. Lengths are
 * percent of the picture height. It is added after the scanlines. Its speed and size are measured; that it starts again
 * once it has left the top of the pane is a choice, no pane of the original rests long enough to show the period. */
#define MENU_BAND_SPEED (0.185f) /* rise in one tick, 5.55 a second */
#define MENU_BAND_EDGE (1.0f)    /* the soft edge on each side */
#define MENU_BAND_HEIGHT (8.3f)  /* between the half strength points */
#define MENU_BAND_CALM_RISE (9.0f) /* a calm pane's band starts this far up */

/* How far the upper half strength point of the band stands above the foot of a resting pane after a time in ticks, a share
 * of a tick included. A main pane's band starts on the foot and enters from below, a calm pane's starts inside. */
float menu_band_rise(MenuGlassKind kind, float pane_height, double ticks);

/* The strength of the band, 0 to 1, at a depth below its upper half strength point. */
float menu_band_strength(float depth);

/* The steel doors move this share of the 4:3 picture's width, each to its side. */
#define MENU_DOOR_TRAVEL (0.287f)

/* The sweeps to black. A sweep is timed in seconds since its start, so it lasts the same at any step rate: it darkens
 * through its pictures, holds the solid black for MENU_SWEEP_HOLD_SECONDS and only then changes the screen. */
typedef enum {
    MENU_SWEEP_MATCH = 0, /* a match start, and every other sweep but the two below: 22 frames of the original to black */
    MENU_SWEEP_TRIALS,    /* a trial start: 36 frames */
    MENU_SWEEP_PAUSE,     /* Pause to Options and back: 20 frames */
    MENU_SWEEP_KINDS
} MenuSweep;

/* The sweep picture that is solid black. The pictures before it are 0 to MENU_SWEEP_SOLID - 1. */
enum { MENU_SWEEP_SOLID = 12 };

/* How long every sweep stands solid black before the screen changes. */
#define MENU_SWEEP_HOLD_SECONDS (0.5)

/* The seconds after its start at which a sweep turns solid. */
double menu_sweep_dark_seconds(MenuSweep sweep);

/* The seconds after its start at which the screen changes: the darkening and the black hold. */
double menu_sweep_seconds(MenuSweep sweep);

/* True once the screen changes. A sum of step lengths that falls short only by rounding counts as there. */
bool menu_sweep_done(MenuSweep sweep, double elapsed);

/* The sweep picture at a time. A time below 0 holds the first and one past the darkening holds the solid. */
int menu_sweep_picture(MenuSweep sweep, double elapsed);

#ifdef __cplusplus
}
#endif

#endif
