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

/* Every fraction of the curves lies well inside -1 to 2. A value outside that, a NaN or an infinity would step by a third
 * or a hundredth for ever and never end the curve, so it counts as where the curve starts. */
static float fraction_or(float v, float start)
{
    return v >= -1.0f && v <= 2.0f ? v : start;
}

void mwui_transition_init(MwuiTransition *t)
{
    if (!t)
        return;
    t->state = MWUI_CLOSED;
    t->x = 0.0f;
    t->y = k_start_y;
}

void mwui_transition_show(MwuiTransition *t)
{
    if (!t)
        return;
    t->state = MWUI_OPEN;
    t->x = 1.0f;
    t->y = 1.0f;
}

int mwui_transition_open(MwuiTransition *t)
{
    if (!t || t->state == MWUI_OPENING || t->state == MWUI_OPEN)
        return 0;
    t->state = MWUI_OPENING;
    return MWUI_EVENT_OPEN_SOUND;
}

int mwui_transition_close(MwuiTransition *t)
{
    if (!t || t->state == MWUI_CLOSING || t->state == MWUI_CLOSED)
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
    if (!before || !now)
        return (MwuiTransition){.state = MWUI_CLOSED, .x = 0.0f, .y = k_start_y};
    const double from_x = fraction_or(before->x, 0.0f), to_x = fraction_or(now->x, 0.0f);
    const double from_y = fraction_or(before->y, k_start_y), to_y = fraction_or(now->y, k_start_y);
    MwuiTransition out = *now;
    out.x = (float)(from_x + (to_x - from_x) * phase);
    out.y = (float)(from_y + (to_y - from_y) * phase);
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
    if (!t)
        return 0;
    t->x = fraction_or(t->x, 0.0f);
    t->y = fraction_or(t->y, k_start_y);
    if (t->state == MWUI_OPENING)
        return open_tick(t);
    if (t->state == MWUI_CLOSING)
        return close_tick(t);
    return 0;
}

int mwui_transition_visible(const MwuiTransition *t)
{
    return t && t->state != MWUI_CLOSED;
}
