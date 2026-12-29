/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The motion of a menu layer. See mwui_transition.h. */
#include "mwui_transition.h"

#include <math.h>

#include "motech/status.h"

/* A motion that grows and folds its panels. */
static bool folds(MwuiMotion motion)
{
    return motion == MWUI_MOTION_SPRING || motion == MWUI_MOTION_CALM || motion == MWUI_MOTION_MAIN;
}

static MenuGlassKind glass_of(MwuiMotion motion)
{
    if (motion == MWUI_MOTION_MAIN)
        return MENU_GLASS_MAIN;
    return motion == MWUI_MOTION_CALM ? MENU_GLASS_CALM : MENU_GLASS_SPRING;
}

static double seconds_of(MwuiMotion motion, bool opening)
{
    switch (motion) {
    case MWUI_MOTION_SPRING:
    case MWUI_MOTION_CALM:
    case MWUI_MOTION_MAIN:
        return (double)(opening ? MWUI_OPEN_TICKS : MWUI_CLOSE_TICKS) * MWUI_TICK_SECONDS;
    case MWUI_MOTION_DOORS:
        return (double)(opening ? MWUI_DOOR_OPEN_TICKS : MWUI_DOOR_CLOSE_TICKS) * MWUI_TICK_SECONDS;
    default:
        return 0.0;
    }
}

int mwui_transition_init(MwuiTransition *t, MwuiMotion motion)
{
    if (!t || motion < MWUI_MOTION_SPRING || motion >= MWUI_MOTION_COUNT)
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

/* The ticks of a motion one way. */
static int ticks_of(MwuiMotion motion, bool entering)
{
    if (motion == MWUI_MOTION_DOORS)
        return entering ? MWUI_DOOR_OPEN_TICKS : MWUI_DOOR_CLOSE_TICKS;
    return entering ? MWUI_OPEN_TICKS : MWUI_CLOSE_TICKS;
}

/* A turn mid way goes on from the picture of the new direction nearest to the one that stands, as the two ways have ticks
 * and curves of their own. A layer that has shown nothing, or stands at rest, keeps its progress. */
static void resume_from(MwuiTransition *t, MwuiPose stood)
{
    if (!(t->page.progress > 0.0) || !(t->page.progress < 1.0) || t->motion == MWUI_MOTION_INSTANT)
        return;
    const int ticks = ticks_of(t->motion, t->page.phase == MOTECH_UI_ENTER);
    double best = t->page.progress;
    float least = INFINITY;
    for (int stands = 1; stands < ticks; ++stands) {
        t->page.progress = (double)stands / (double)ticks;
        const MwuiPose pose = mwui_transition_pose(t);
        const float apart = fabsf(pose.rows.x - stood.rows.x) + fabsf(pose.rows.y - stood.rows.y) +
                            fabsf(pose.doors - stood.doors);
        if (apart < least) {
            least = apart;
            best = t->page.progress;
        }
    }
    t->page.progress = best;
}

int mwui_transition_open(MwuiTransition *t)
{
    if (!t || t->page.phase == MOTECH_UI_ENTER || t->page.phase == MOTECH_UI_OPEN)
        return 0;
    const MwuiPose stood = mwui_transition_pose(t);
    motech_ui_page_open(&t->page);
    resume_from(t, stood);
    return MWUI_EVENT_OPEN_SOUND;
}

int mwui_transition_close(MwuiTransition *t)
{
    if (!t || t->page.phase == MOTECH_UI_EXIT || t->page.phase == MOTECH_UI_CLOSED)
        return 0;
    const MwuiPose stood = mwui_transition_pose(t);
    motech_ui_page_close(&t->page);
    resume_from(t, stood);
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
    return t && (folds(t->motion) || t->motion == MWUI_MOTION_DOORS) ? MWUI_SWITCH_HOLD_TICKS : 0;
}

MwuiPose mwui_transition_pose(const MwuiTransition *t)
{
    MwuiPose pose = {.rows = {0.0f, 0.0f}, .glass = {0.5f, 0.5f, 0.5f, 0.5f}, .doors = 0.0f, .visible = false,
                     .moving = false};
    if (!t || t->page.phase == MOTECH_UI_CLOSED)
        return pose;
    pose.visible = true;
    pose.moving = t->page.phase != MOTECH_UI_OPEN;
    pose.rows = (MenuScale){1.0f, 1.0f};
    pose.glass = (MenuGlass){0.0f, 0.0f, 1.0f, 1.0f};
    pose.doors = 1.0f;
    if (t->page.phase == MOTECH_UI_OPEN || t->motion == MWUI_MOTION_INSTANT)
        return pose;
    const bool entering = t->page.phase == MOTECH_UI_ENTER;
    const bool doors = t->motion == MWUI_MOTION_DOORS;
    const int ticks = ticks_of(t->motion, entering);
    /* The progress counts up to open, so a closing has run the ticks it lacks. A motion's first step shows its tick 0. */
    const int stands = (int)lround(t->page.progress * (double)ticks);
    const int tick = (entering ? stands : ticks - stands) - 1;
    if (doors) {
        pose.doors = 1.0f - menu_door_offset(entering, tick);
    } else {
        pose.rows = menu_rows(entering, tick);
        pose.glass = menu_glass(glass_of(t->motion), entering, tick);
    }
    return pose;
}

/* The value a share of the way from one to another. */
static float between(float from, float to, float share)
{
    return from + (to - from) * share;
}

MwuiPose mwui_pose_blend(MwuiPose from, MwuiPose to, double phase)
{
    if (phase >= 1.0)
        return to; /* a pose at rest is found by its exact numbers, so the end is not computed */
    const float share = phase > 0.0 ? (float)phase : 0.0f;
    return (MwuiPose){.rows = {between(from.rows.x, to.rows.x, share), between(from.rows.y, to.rows.y, share)},
                      .glass = {between(from.glass.x0, to.glass.x0, share), between(from.glass.y0, to.glass.y0, share),
                                between(from.glass.x1, to.glass.x1, share), between(from.glass.y1, to.glass.y1, share)},
                      .doors = between(from.doors, to.doors, share),
                      .visible = from.visible || to.visible,
                      .moving = from.moving || to.moving};
}
