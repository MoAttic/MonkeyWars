/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_BAY_MOTION_H
#define UI_BAY_MOTION_H
/* How the fighter bays of a menu change from the width of the menu before to their own.
 *
 * Every menu with bays names the width it wants and how it gets there. One width is in force at a time and the steel, the rack,
 * the badge and the scissor and the camera of the 3D picture all follow it. Time is in seconds.
 * Pure C: nothing reads a clock or a screen. */
#include <stdbool.h>

#include "qcommon/com_curves.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The widths of a bay in percent of the cartridge's. */
enum { BAY_WIDTH_CLASSIC = 100, BAY_WIDTH_WIDE = 200 };

/* How a menu takes the bays over from the menu before. */
typedef enum BayTransition {
    BAY_SNAP,       /* at once, for a menu that stands beside pages that never move */
    BAY_DOOR_SLIDE, /* the inner pillar slides, and the 3D picture opens or closes with it */
    BAY_CROSSFADE   /* the pillars stand still and the picture comes up from black, for a menu as wide as the one before */
} BayTransition;

/* How long each takes. */
#define BAY_OPEN_SECONDS (12.0 / 60.0)
#define BAY_CLOSE_SECONDS (10.0 / 60.0)
#define BAY_FADE_SECONDS (8.0 / 60.0)

/* The bays of the menus. A zeroed value stands for no menu yet, whose bays are as wide as the cartridge's. */
typedef struct BayMotion {
    int menu;          /* the menu whose bays these are, 0 for none yet */
    int from, to;      /* the widths the slide runs between, 0 for the cartridge's */
    double at, takes;  /* how far it is and how long it takes, equal at rest */
    bool fades;        /* the picture comes up from black */
} BayMotion;

/* The width in force, in percent. */
static inline int bay_motion_width(const BayMotion *bay)
{
    const int from = bay->from ? bay->from : BAY_WIDTH_CLASSIC;
    const int to = bay->to ? bay->to : BAY_WIDTH_CLASSIC;
    if (bay->at >= bay->takes)
        return to;
    const float t = (float)(bay->at / bay->takes), left = 1.0f - t;
    /* opening starts fast and settles, closing starts and ends soft */
    const float eased = to > from ? 1.0f - left * left * left : Com_Smoothstep(t);
    return from + (int)((float)(to - from) * eased + (to > from ? 0.5f : -0.5f));
}

/* The share of the extra cells of a wide window (bay_extra.h) that bays of a width in percent take, 0 to 1. Bays that show their
 * racks take them all. Those of character select cover their racks and take none, and a bay on its way between the two takes
 * more as it uncovers its rack, so the rack slides out from under it. */
static inline float bay_motion_gives(int percent)
{
    return (float)(BAY_WIDTH_WIDE - percent) / (float)(BAY_WIDTH_WIDE - BAY_WIDTH_CLASSIC);
}

/* The black over the picture, 255 for none of the picture and 0 for all of it. */
static inline int bay_motion_black(const BayMotion *bay)
{
    return bay->fades && bay->at < bay->takes ? 255 - (int)(255.0 * bay->at / bay->takes) : 0;
}

/* True while a step would change what the bays show. */
static inline bool bay_motion_moves(const BayMotion *bay)
{
    return bay->at < bay->takes;
}

/* Hands the bays to a menu that wants a width. The same menu with the same width changes nothing, so every build of a page may
 * call it. A slide that is under way goes on from the width in force. */
static inline void bay_motion_aim(BayMotion *bay, int menu, int width, BayTransition how)
{
    const int now = bay_motion_width(bay), to = bay->to ? bay->to : BAY_WIDTH_CLASSIC;
    const bool entered = bay->menu != menu;
    if (!entered && width == to)
        return;
    const bool first = bay->menu == 0;
    *bay = (BayMotion){.menu = menu, .from = now, .to = width};
    if (how == BAY_SNAP)
        return;
    if (width != now) {
        bay->takes = width > now ? BAY_OPEN_SECONDS : BAY_CLOSE_SECONDS;
    } else if (how == BAY_CROSSFADE && !first) {
        bay->fades = true;
        bay->takes = BAY_FADE_SECONDS;
    }
}

/* Keeps the picture black while what it shows is not there yet. It comes up from black after that. True when the picture
 * changed. */
static inline bool bay_motion_hold(BayMotion *bay)
{
    const int width = bay_motion_width(bay);
    const bool lit = bay_motion_black(bay) < 255;
    *bay = (BayMotion){.menu = bay->menu, .from = width, .to = width, .takes = BAY_FADE_SECONDS, .fades = true};
    return lit;
}

/* Moves the bays by a time. True when they changed, so the page is built again. A sum of steps that falls short of the end only
 * by rounding is at the end. */
static inline bool bay_motion_step(BayMotion *bay, double seconds)
{
    if (!bay_motion_moves(bay))
        return false;
    bay->at += seconds;
    if (bay->at > bay->takes - 1e-6)
        bay->at = bay->takes;
    return true;
}

#ifdef __cplusplus
}
#endif
#endif
