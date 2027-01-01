/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The right console of a Trials map that slides out as a drawer. See trial_drawer.h.
 */
#include "ui/screens/trial_drawer.h"

#include <math.h>

#include "qcommon/com_curves.h"
#include "ui/bay_motion.h"
#include "ui/map_glide.h"
#include "ui/mwui_menu.h"

/** The most columns a page takes, those of 16:9. */
static constexpr float COLUMNS_MOST = (float)MWUI_PAGE_ROWS * 16.0f / 9.0f;

static struct {
    TrialDrawerHolds holds;
    bool out;         /* where it is sent */
    float from;       /* the share of it that was out as the slide began */
    double at, takes; /* how far the slide is and how long it takes, equal at rest */
    float right;      /* the right edge of the chosen stage */
    float room;       /* the columns the window has room for, 0 before the first step */
    MapGlide map;
} s_drawer;

/** Gives the share of the drawer that is out. Out starts fast and settles, in starts and ends soft, as the bays of character select. */
static float share_out(void) {
    const float to = s_drawer.out ? 1.0f : 0.0f;
    if (s_drawer.at >= s_drawer.takes) {
        return to;
    }
    const float t = (float)(s_drawer.at / s_drawer.takes), left = 1.0f - t;
    const float eased = s_drawer.out ? 1.0f - left * left * left : Com_Smoothstep(t);
    return s_drawer.from + (to - s_drawer.from) * eased;
}

/** Sends the drawer to one of its ends from where it is. */
static void send(bool out) {
    if (s_drawer.out == out) {
        return;
    }
    s_drawer.from = share_out();
    s_drawer.out = out;
    s_drawer.at = 0.0;
    s_drawer.takes = out ? BAY_OPEN_SECONDS : BAY_CLOSE_SECONDS;
}

void TrialDrawer_Show(TrialDrawerHolds holds) {
    s_drawer.holds = holds;
    send(true);
}

void TrialDrawer_Hide(void) {
    send(false);
}

void TrialDrawer_Shut(void) {
    s_drawer.out = false;
    s_drawer.at = s_drawer.takes = 0.0;
    s_drawer.map = (MapGlide){0};
}

bool TrialDrawer_IsOut(void) {
    return s_drawer.out;
}

TrialDrawerHolds TrialDrawer_Holds(void) {
    return s_drawer.holds;
}

bool TrialDrawer_Asks(void) {
    return s_drawer.out && s_drawer.holds == TRIAL_DRAWER_MATCH;
}

bool TrialDrawer_ShowsArena(void) {
    return TrialDrawer_Asks() && s_drawer.at >= s_drawer.takes;
}

bool TrialDrawer_Shows(void) {
    return s_drawer.out || s_drawer.at < s_drawer.takes;
}

float TrialDrawer_Shift(void) {
    return TRIAL_DRAWER_TRAVEL * (1.0f - share_out());
}

float TrialDrawer_Glide(void) {
    return s_drawer.map.at;
}

float TrialDrawer_Columns(void) {
    return fminf(fmaxf(s_drawer.room, (float)MWUI_PAGE_COLUMNS), COLUMNS_MOST);
}

bool TrialDrawer_Spills(void) {
    return s_drawer.room > COLUMNS_MOST + 0.5f;
}

void TrialDrawer_Clear(float right) {
    s_drawer.right = right;
}

/** Aims the map. The drawer is held to the right and the map to the middle, so a wide window has more room between the two. */
static void aim_map(void) {
    const float wider = 0.5f * (TrialDrawer_Columns() - (float)MWUI_PAGE_COLUMNS);
    const float edge = s_drawer.out ? TRIAL_DRAWER_LEFT - TRIAL_DRAWER_CLEAR : (float)TRIAL_DRAWER_REST;
    s_drawer.map.aim = fmaxf(s_drawer.right - edge - wider, 0.0f);
}

TrialDrawerStep TrialDrawer_Step(double seconds, float columns) {
    static constexpr double ROUNDING = 1e-6; /* a sum of steps that falls short of the end only by this is at the end */
    TrialDrawerStep step = {.moved = columns != s_drawer.room};
    s_drawer.room = columns;
    if (s_drawer.at < s_drawer.takes) {
        step.moved = true;
        step.leaves = s_drawer.at == 0.0;
        s_drawer.at += seconds;
        if (s_drawer.at > s_drawer.takes - ROUNDING) {
            s_drawer.at = s_drawer.takes;
            step.lands = true;
        }
    }
    aim_map();
    const bool glides = MapGlide_Step(&s_drawer.map, seconds);
    step.moved = step.moved || glides;
    return step;
}
