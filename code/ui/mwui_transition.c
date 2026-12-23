/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu lifecycle of the declarative menu. See mwui_transition.h. */
#include "mwui_transition.h"

/* The cartridge's constants (g_fadeProgress*, g_fadeWidgetInitial*). */
static const float k_scale = 0.33333334f;    /* g_fadeWidgetInitialScale: the step of x and y each tick */
static const float k_start_y = 0.05f;        /* g_fadeWidgetInitialProgress: where y starts and where a closing leaves it */
static const float k_open_target = 1.0f;     /* g_fadeProgressTarget */
static const float k_open_overshoot = 1.2f;  /* g_fadeProgressMinimum: where y lands the tick it passes the target */
static const float k_open_retreat = 0.01f;   /* g_fadeProgressRetreatStep: x above its target steps down by this */
static const float k_close_floor = 0.05f;    /* g_fadeProgressAlternateTarget */
static const float k_close_y_max = 1.0f;     /* g_fadeProgressHorizontalMaximum */
static const float k_close_y_rise = 1.0f;    /* g_fadeProgressAdvanceStep: y under its floor steps up by this */
static const float k_close_x_max = 1.0f;     /* g_fadeProgressMaximum */
static const float k_close_x_rise = 0.01f;   /* g_fadeProgressHorizontalAdvanceStep: x below zero steps up by this */

void mwui_transition_init(MwuiTransition *t)
{
    t->state = MWUI_CLOSED;
    t->x = 0.0f;
    t->y = k_start_y;
}

void mwui_transition_show(MwuiTransition *t)
{
    t->state = MWUI_OPEN;
    t->x = 1.0f;
    t->y = 1.0f;
}

int mwui_transition_open(MwuiTransition *t)
{
    if (t->state == MWUI_OPENING || t->state == MWUI_OPEN)
        return 0;
    t->state = MWUI_OPENING;
    return MWUI_EVENT_OPEN_SOUND;
}

int mwui_transition_close(MwuiTransition *t)
{
    if (t->state == MWUI_CLOSING || t->state == MWUI_CLOSED)
        return 0;
    t->state = MWUI_CLOSING;
    return MWUI_EVENT_CLOSE_SOUND;
}

MwuiTransition mwui_transition_at(const MwuiTransition *before, const MwuiTransition *now, double phase)
{
    if (!(phase > 0.0))
        phase = 0.0;
    else if (phase > 1.0)
        phase = 1.0;
    MwuiTransition out = *now;
    out.x = (float)((double)before->x + ((double)now->x - (double)before->x) * phase);
    out.y = (float)((double)before->y + ((double)now->y - (double)before->y) * phase);
    return out;
}

/* Smp_UpdateFadeProgress, phase 1: x first, then y, one of them a tick. */
static int open_tick(MwuiTransition *t)
{
    if (t->x != k_open_target) {
        if (t->x < k_open_target) {
            float r = t->x + k_scale;
            if (r < 0.0f)
                r = 0.0f;
            else if (k_open_target < r)
                r = k_open_target;
            t->x = r;
        } else {
            t->x -= k_open_retreat;
        }
    } else if (t->y != k_open_target) {
        if (t->y < k_open_target) {
            t->y += k_scale;
            if (k_open_target < t->y)
                t->y = k_open_overshoot;
        } else {
            t->y = k_open_target;
            t->state = MWUI_OPEN;
            return MWUI_EVENT_OPENED;
        }
    } else {
        t->state = MWUI_OPEN; /* x and y already stand at the target */
        return MWUI_EVENT_OPENED;
    }
    return 0;
}

/* Smp_UpdateFadeProgress, phase 2: y down to its floor, then x down to zero, then the end. */
static int close_tick(MwuiTransition *t)
{
    if (k_close_floor < t->y - k_close_floor) {
        if (k_close_floor < t->y) {
            float r = t->y - k_scale;
            if (r < k_close_floor)
                r = k_close_floor;
            else if (k_close_y_max < r)
                r = k_close_y_max;
            t->y = r;
        } else {
            t->y += k_close_y_rise;
        }
    } else if (t->x != 0.0f) {
        if (0.0f < t->x) {
            float r = t->x - k_scale;
            if (r < 0.0f)
                r = 0.0f;
            else if (k_close_x_max < r)
                r = k_close_x_max;
            t->x = r;
        } else {
            t->x += k_close_x_rise;
        }
    } else {
        t->state = MWUI_CLOSED;
        t->y = k_start_y;
        return MWUI_EVENT_CLOSED;
    }
    return 0;
}

int mwui_transition_step(MwuiTransition *t)
{
    if (t->state == MWUI_OPENING)
        return open_tick(t);
    if (t->state == MWUI_CLOSING)
        return close_tick(t);
    return 0;
}

int mwui_transition_visible(const MwuiTransition *t)
{
    return t->state != MWUI_CLOSED;
}

void mwui_sweep_begin(MwuiSweep *s)
{
    s->frames_left = MWUI_SWEEP_FRAMES;
}

int mwui_sweep_step(MwuiSweep *s)
{
    if (s->frames_left <= 0)
        return -1;
    return --s->frames_left;
}

void mwui_handoff_begin(MwuiHandoff *h)
{
    mwui_sweep_begin(&h->sweep);
    h->swapped = 0;
}

int mwui_handoff_step(MwuiHandoff *h, MwuiTransition *from, MwuiTransition *to, int *events)
{
    const int frame = mwui_sweep_step(&h->sweep);
    if (events)
        *events = 0;
    if (frame >= 0 && !h->swapped) {
        /* The first frame is solid: the swap shows nowhere. The outgoing screen ends and the incoming one opens and takes
         * its first tick in this same call, so it is never a screen of no extent. */
        mwui_transition_init(from);
        const int started = mwui_transition_open(to);
        const int ticked = mwui_transition_step(to);
        if (events)
            *events = started | ticked;
        h->swapped = 1;
    }
    return frame;
}
