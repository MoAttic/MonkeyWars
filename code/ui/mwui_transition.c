/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The motion of a menu layer. See mwui_transition.h. */
#include "mwui_transition.h"

#include "motech/status.h"

/* The knots of a panel's curves at even steps of its progress, from shut to open. A closing reads them from the open end down.
 * The original's two directions are not mirrors of each other, so each has its own pair, and a panel with no spring opens on
 * a pair of its own. */
static const float k_width_open[MWUI_OPEN_TICKS + 1] = {0.0f, 2.0f / 3.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
static const float k_height_open[MWUI_OPEN_TICKS + 1] = {0.05f, 0.05f, 0.05f, 0.05f + 1.0f / 3.0f, 0.05f + 2.0f / 3.0f, 1.2f,
                                                         1.0f};
static const float k_width_unfold[MWUI_UNFOLD_TICKS + 1] = {0.0f, 2.0f / 3.0f, 1.0f, 1.0f, 1.0f, 1.0f};
static const float k_height_unfold[MWUI_UNFOLD_TICKS + 1] = {0.05f, 0.05f, 0.05f, 0.5f, 0.86f, 1.0f};
static const float k_width_close[MWUI_CLOSE_TICKS + 1] = {0.0f, 1.0f / 3.0f, 2.0f / 3.0f, 1.0f, 1.0f, 1.0f, 1.0f};
static const float k_height_close[MWUI_CLOSE_TICKS + 1] = {0.05f, 0.05f, 0.05f, 0.05f, 1.0f / 3.0f, 2.0f / 3.0f, 1.0f};

/* The value of a curve of steps + 1 knots at a progress from 0 to 1. */
static float knot_at(const float *knots, int steps, double progress)
{
    const double at = progress * (double)steps;
    if (!(at > 0.0))
        return knots[0];
    if (at >= (double)steps)
        return knots[steps];
    const int low = (int)at;
    const float share = (float)(at - (double)low);
    return knots[low] + (knots[low + 1] - knots[low]) * share;
}

/* A motion that grows and folds its panels. */
static bool folds(MwuiMotion motion)
{
    return motion == MWUI_MOTION_EXPAND || motion == MWUI_MOTION_UNFOLD;
}

static double seconds_of(MwuiMotion motion, bool opening)
{
    switch (motion) {
    case MWUI_MOTION_EXPAND:
        return (double)(opening ? MWUI_OPEN_TICKS : MWUI_CLOSE_TICKS) * MWUI_TICK_SECONDS;
    case MWUI_MOTION_UNFOLD:
        return (double)(opening ? MWUI_UNFOLD_TICKS : MWUI_CLOSE_TICKS) * MWUI_TICK_SECONDS;
    case MWUI_MOTION_DOORS:
        return (double)(opening ? MWUI_DOOR_OPEN_TICKS : MWUI_DOOR_CLOSE_TICKS) * MWUI_TICK_SECONDS;
    default:
        return 0.0;
    }
}

int mwui_transition_init(MwuiTransition *t, MwuiMotion motion)
{
    if (!t || motion < MWUI_MOTION_EXPAND || motion >= MWUI_MOTION_COUNT)
        return MOTECH_ERR_INVALID;
    MoTechUiPage page;
    const int status = motech_ui_page_init(&page, seconds_of(motion, true), seconds_of(motion, false));
    if (status != MOTECH_OK)
        return status;
    *t = (MwuiTransition){.page = page, .motion = motion, .reported = MOTECH_UI_CLOSED};
    return MOTECH_OK;
}

void mwui_transition_show(MwuiTransition *t)
{
    if (!t)
        return;
    t->page.phase = MOTECH_UI_OPEN;
    t->page.progress = 1.0;
    t->reported = MOTECH_UI_OPEN;
}

int mwui_transition_open(MwuiTransition *t)
{
    if (!t || t->page.phase == MOTECH_UI_ENTER || t->page.phase == MOTECH_UI_OPEN)
        return 0;
    motech_ui_page_open(&t->page);
    return MWUI_EVENT_OPEN_SOUND;
}

int mwui_transition_close(MwuiTransition *t)
{
    if (!t || t->page.phase == MOTECH_UI_EXIT || t->page.phase == MOTECH_UI_CLOSED)
        return 0;
    motech_ui_page_close(&t->page);
    /* A page that never advanced, or one with no closing time, is closed at once: the next step still answers for it. */
    t->reported = MOTECH_UI_EXIT;
    return MWUI_EVENT_CLOSE_SOUND;
}

int mwui_transition_step(MwuiTransition *t)
{
    if (!t || motech_ui_page_advance(&t->page, MWUI_TICK_SECONDS) != MOTECH_OK || t->page.phase == t->reported)
        return 0;
    if (t->page.phase != MOTECH_UI_OPEN && t->page.phase != MOTECH_UI_CLOSED)
        return 0;
    t->reported = t->page.phase;
    return t->page.phase == MOTECH_UI_OPEN ? MWUI_EVENT_OPENED : MWUI_EVENT_CLOSED;
}

int mwui_transition_hold_ticks(const MwuiTransition *t)
{
    return t && folds(t->motion) ? MWUI_SWITCH_HOLD_TICKS : 0;
}

MwuiPose mwui_transition_pose(const MwuiTransition *t)
{
    MwuiPose pose = {.x = 0.0f, .y = k_height_close[0], .doors = 0.0f, .visible = false, .moving = false};
    if (!t || t->page.phase == MOTECH_UI_CLOSED)
        return pose;
    pose.visible = true;
    pose.moving = t->page.phase != MOTECH_UI_OPEN;
    const double progress = t->page.progress;
    if (folds(t->motion)) {
        if (t->page.phase == MOTECH_UI_EXIT) {
            pose.x = knot_at(k_width_close, MWUI_CLOSE_TICKS, progress);
            pose.y = knot_at(k_height_close, MWUI_CLOSE_TICKS, progress);
        } else if (t->motion == MWUI_MOTION_UNFOLD) {
            pose.x = knot_at(k_width_unfold, MWUI_UNFOLD_TICKS, progress);
            pose.y = knot_at(k_height_unfold, MWUI_UNFOLD_TICKS, progress);
        } else {
            pose.x = knot_at(k_width_open, MWUI_OPEN_TICKS, progress);
            pose.y = knot_at(k_height_open, MWUI_OPEN_TICKS, progress);
        }
        pose.doors = 1.0f;
    } else {
        pose.x = 1.0f;
        pose.y = 1.0f;
        pose.doors = motech_ui_page_value(&t->page);
    }
    return pose;
}

static float blend(float from, float to, float share)
{
    return from + (to - from) * share;
}

MwuiPose mwui_transition_at(const MwuiTransition *before, const MwuiTransition *now, double phase)
{
    if (!(phase > 0.0))
        phase = 0.0;
    else if (phase > 1.0)
        phase = 1.0;
    if (!before || !now)
        return mwui_transition_pose(nullptr);
    const MwuiPose from = mwui_transition_pose(before), to = mwui_transition_pose(now);
    MwuiPose out = to;
    out.x = blend(from.x, to.x, (float)phase);
    out.y = blend(from.y, to.y, (float)phase);
    out.doors = blend(from.doors, to.doors, (float)phase);
    out.moving = to.moving || (phase < 1.0 && from.moving);
    return out;
}
