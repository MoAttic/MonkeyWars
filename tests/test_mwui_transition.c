/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu motion (code/ui/mwui_transition.c): the panel curves, the console doors, the instant pause panel, reversals and
 * the blend between two ticks. */
#include "ui/mwui_transition.h"
#include "motech/status.h"
#include "test_check.h"
#include <math.h>
#include <stddef.h>

static int near(float a, float b)
{
    return fabsf(a - b) < 1e-4f;
}

static MwuiTransition made(MwuiMotion motion)
{
    MwuiTransition t;
    Test_Check(mwui_transition_init(&t, motion) == MOTECH_OK, "a known motion starts");
    return t;
}

static void bad_motion_is_refused(void)
{
    MwuiTransition t;
    Test_Check(mwui_transition_init(&t, MWUI_MOTION_COUNT) == MOTECH_ERR_INVALID &&
                   mwui_transition_init(NULL, MWUI_MOTION_EXPAND) == MOTECH_ERR_INVALID,
               "an unknown motion and no transition are refused");
    mwui_transition_show(NULL);
    Test_Check(mwui_transition_open(NULL) == 0 && mwui_transition_close(NULL) == 0 && mwui_transition_step(NULL) == 0 &&
                   !mwui_transition_pose(NULL).visible && !mwui_transition_at(NULL, NULL, 0.5).visible,
               "no transition does nothing");
}

static void panel_opening_curve(void)
{
    MwuiTransition t = made(MWUI_MOTION_EXPAND);
    Test_Check(!mwui_transition_pose(&t).visible && mwui_transition_step(&t) == 0, "a closed panel is unseen and still");
    Test_Check(mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND && mwui_transition_pose(&t).visible,
               "opening plays the open sound and shows the panel");
    Test_Check(mwui_transition_open(&t) == 0, "a second open asks for no second sound");
    const float x[MWUI_OPEN_TICKS] = {2.0f / 3.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    const float y[MWUI_OPEN_TICKS] = {0.05f, 0.05f, 0.05f + 1.0f / 3.0f, 0.05f + 2.0f / 3.0f, 1.2f, 1.0f};
    for (int tick = 0; tick < MWUI_OPEN_TICKS; ++tick) {
        const int events = mwui_transition_step(&t);
        const MwuiPose pose = mwui_transition_pose(&t);
        Test_Check(near(pose.x, x[tick]) && near(pose.y, y[tick]), "each tick of the opening follows the original's curve");
        Test_Check(events == (tick == MWUI_OPEN_TICKS - 1 ? MWUI_EVENT_OPENED : 0), "the opening ends on its sixth tick");
    }
    Test_Check(mwui_transition_step(&t) == 0 && !mwui_transition_pose(&t).moving, "an open panel stays and says so once");
}

/* A calm panel takes five ticks, lands on its size with no spring and closes as any panel does. */
static void calm_panel_opening_curve(void)
{
    MwuiTransition t = made(MWUI_MOTION_UNFOLD);
    Test_Check(mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND, "a calm panel opens with the sound of any panel");
    const float x[MWUI_UNFOLD_TICKS] = {2.0f / 3.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    const float y[MWUI_UNFOLD_TICKS] = {0.05f, 0.05f, 0.5f, 0.86f, 1.0f};
    for (int tick = 0; tick < MWUI_UNFOLD_TICKS; ++tick) {
        const int events = mwui_transition_step(&t);
        const MwuiPose pose = mwui_transition_pose(&t);
        Test_Check(near(pose.x, x[tick]) && near(pose.y, y[tick]), "each tick of the calm opening follows its curve");
        Test_Check(events == (tick == MWUI_UNFOLD_TICKS - 1 ? MWUI_EVENT_OPENED : 0), "the calm opening ends on its fifth tick");
    }
    Test_Check(mwui_transition_close(&t) == MWUI_EVENT_CLOSE_SOUND && mwui_transition_hold_ticks(&t) == MWUI_SWITCH_HOLD_TICKS,
               "a calm panel closes with the sound and holds the rock as any panel does");
    int ticks = 0;
    while (ticks < 16 && mwui_transition_pose(&t).visible) {
        (void)mwui_transition_step(&t);
        ++ticks;
    }
    Test_Check(ticks == MWUI_CLOSE_TICKS, "it closes in the ticks of any panel");
}

static void panel_closing_curve(void)
{
    MwuiTransition t = made(MWUI_MOTION_EXPAND);
    mwui_transition_show(&t);
    Test_Check(mwui_transition_close(&t) == MWUI_EVENT_CLOSE_SOUND, "closing plays the close sound");
    Test_Check(mwui_transition_close(&t) == 0, "a second close asks for no second sound");
    const float x[MWUI_CLOSE_TICKS - 1] = {1.0f, 1.0f, 1.0f, 2.0f / 3.0f, 1.0f / 3.0f};
    const float y[MWUI_CLOSE_TICKS - 1] = {2.0f / 3.0f, 1.0f / 3.0f, 0.05f, 0.05f, 0.05f};
    for (int tick = 0; tick < MWUI_CLOSE_TICKS - 1; ++tick) {
        Test_Check(mwui_transition_step(&t) == 0, "the closing is still under way");
        const MwuiPose pose = mwui_transition_pose(&t);
        Test_Check(near(pose.x, x[tick]) && near(pose.y, y[tick]), "each tick of the closing follows the original's curve");
    }
    Test_Check(mwui_transition_step(&t) == MWUI_EVENT_CLOSED && !mwui_transition_pose(&t).visible,
               "the closing ends on its sixth tick and nothing is left to draw");
    Test_Check(mwui_transition_close(&t) == 0, "a closed panel asks for no close sound");
}

static void doors_slide_out_and_back(void)
{
    MwuiTransition t = made(MWUI_MOTION_DOORS);
    Test_Check(mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND && mwui_transition_pose(&t).doors == 0.0f,
               "doors start past the sides of the screen");
    float last = 0.0f;
    for (int tick = 0; tick < MWUI_DOOR_OPEN_TICKS; ++tick) {
        (void)mwui_transition_step(&t);
        const float doors = mwui_transition_pose(&t).doors;
        Test_Check(near(doors - last, 1.0f / (float)MWUI_DOOR_OPEN_TICKS), "each tick brings the doors in by the same way");
        last = doors;
    }
    Test_Check(near(last, 1.0f) && !mwui_transition_pose(&t).moving, "the doors are at rest after their ticks");
    Test_Check(mwui_transition_close(&t) == MWUI_EVENT_CLOSE_SOUND, "leaving sounds");
    int ticks = 0;
    for (; ticks < 16 && mwui_transition_pose(&t).visible; ++ticks) {
        (void)mwui_transition_step(&t);
        Test_Check(mwui_transition_pose(&t).doors < last || !mwui_transition_pose(&t).visible, "each tick parts them further");
        last = mwui_transition_pose(&t).doors;
    }
    Test_Check(ticks == MWUI_DOOR_CLOSE_TICKS && mwui_transition_hold_ticks(&t) == 0, "doors are gone in four ticks, no hold");
}

static void pause_panel_is_instant(void)
{
    MwuiTransition t = made(MWUI_MOTION_INSTANT);
    Test_Check(mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND, "the pause sounds");
    const MwuiPose open = mwui_transition_pose(&t);
    Test_Check(open.visible && !open.moving && open.x == 1.0f && open.y == 1.0f, "it is whole at once");
    Test_Check(mwui_transition_step(&t) == MWUI_EVENT_OPENED, "the first tick answers opened");
    Test_Check(mwui_transition_close(&t) == MWUI_EVENT_CLOSE_SOUND && !mwui_transition_pose(&t).visible,
               "closing leaves no bar behind");
    Test_Check(mwui_transition_step(&t) == MWUI_EVENT_CLOSED && mwui_transition_hold_ticks(&t) == 0, "the next tick answers closed");
}

static void reversal_keeps_its_progress(void)
{
    MwuiTransition t = made(MWUI_MOTION_DOORS);
    (void)mwui_transition_open(&t);
    (void)mwui_transition_step(&t);
    const float before = mwui_transition_pose(&t).doors;
    (void)mwui_transition_close(&t);
    Test_Check(near(mwui_transition_pose(&t).doors, before), "turning round does not jump");
    (void)mwui_transition_open(&t);
    Test_Check(near(mwui_transition_pose(&t).doors, before), "nor does turning back");
}

static void closing_before_the_first_tick_still_ends(void)
{
    for (int motion = 0; motion < MWUI_MOTION_COUNT; ++motion) {
        MwuiTransition t = made((MwuiMotion)motion);
        (void)mwui_transition_open(&t);
        Test_Check(mwui_transition_close(&t) == MWUI_EVENT_CLOSE_SOUND, "a screen that never moved closes");
        Test_Check(mwui_transition_step(&t) == MWUI_EVENT_CLOSED, "the next tick answers closed");
        Test_Check(mwui_transition_step(&t) == 0, "and says so once");
    }
}

/* A render between two menu ticks blends the step at any render rate. */
static void render_blend_is_continuous(void)
{
    MwuiTransition t = made(MWUI_MOTION_EXPAND);
    (void)mwui_transition_open(&t);
    const double rates[] = {30.0, 37.0, 60.0, 120.0, 240.0, 984.0};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        const unsigned renders = (unsigned)(rates[r] / 30.0 + 0.5); /* renders inside one menu tick of 1 / 30 s */
        const MwuiTransition before = t;
        (void)mwui_transition_step(&t);
        const float from = mwui_transition_pose(&before).x, to = mwui_transition_pose(&t).x;
        float last = from;
        for (unsigned i = 1; i <= renders; ++i) {
            const float shown = mwui_transition_at(&before, &t, (double)i / (double)renders).x;
            Test_Check(shown + 1e-5f >= last || to < from, "a blend never steps back");
            Test_Check(fabsf(shown - last) <= fabsf(to - from) / (float)renders + 1e-4f, "a blend moves one share a render");
            last = shown;
        }
        Test_Check(near(last, to), "the last render of a tick shows the newest tick");
    }
    MwuiTransition a = made(MWUI_MOTION_EXPAND), b = made(MWUI_MOTION_EXPAND);
    (void)mwui_transition_open(&a);
    mwui_transition_show(&b);
    const float start = mwui_transition_pose(&a).x;
    Test_Check(near(mwui_transition_at(&a, &b, -4.0).x, start) && near(mwui_transition_at(&a, &b, NAN).x, start) &&
                   near(mwui_transition_at(&a, &b, 9.0).y, 1.0f),
               "the phase is clamped and a bad one counts as 0");
}

int main(void)
{
    bad_motion_is_refused();
    panel_opening_curve();
    calm_panel_opening_curve();
    panel_closing_curve();
    doors_slide_out_and_back();
    pause_panel_is_instant();
    reversal_keeps_its_progress();
    closing_before_the_first_tick_still_ends();
    render_blend_is_continuous();
    return 0;
}
