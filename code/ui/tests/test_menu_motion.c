/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_menu_motion.c
 * @brief Every curve of the menu motion (menu_motion.h) against its measure on the original, and the invariants of the
 *        transition that steps through them.
 */
#include <math.h>

#include "../../../tests/test_check.h"
#include "../menu_motion.h"
#include "../mwui_transition.h"
#include "motech/status.h"

/** Tells whether two numbers agree to a thousandth. */
static bool near(float a, float b)
{
    return fabsf(a - b) < 1e-3f;
}

/** The rows: a line, then up to 1.2 for exactly one tick, and down to nothing. */
static void check_rows(void)
{
    static const float enter_x[MENU_ENTER_TICKS] = {0.667f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    static const float enter_y[MENU_ENTER_TICKS] = {0.063f, 0.063f, 0.385f, 0.714f, 1.2f, 1.0f};
    static const float exit_x[MENU_EXIT_TICKS] = {1.0f, 1.0f, 1.0f, 0.667f, 0.333f};
    static const float exit_y[MENU_EXIT_TICKS] = {0.667f, 0.333f, 0.046f, 0.046f, 0.046f};
    int over = 0;
    for (int t = 0; t < MENU_ENTER_TICKS; ++t) {
        const MenuScale s = menu_rows(true, t);
        Test_Check(near(s.x, enter_x[t]) && near(s.y, enter_y[t]), "the rows enter as measured");
        over += s.y > 1.0f;
    }
    Test_Check(over == 1 && near(menu_rows(true, 4).y, 1.2f), "the rows overshoot to 1.2 for one tick");
    for (int t = 0; t < MENU_EXIT_TICKS; ++t) {
        const MenuScale s = menu_rows(false, t);
        Test_Check(near(s.x, exit_x[t]) && near(s.y, exit_y[t]), "the rows leave as measured");
    }
    Test_Check(menu_rows(true, -1).y == 0.0f && menu_rows(true, 99).y == 1.0f && menu_rows(false, -1).y == 1.0f &&
                   menu_rows(false, MENU_EXIT_TICKS).y == 0.0f,
               "the rows stand at their ends outside the motion");
}

/** The glass of each kind: rest is the rest rect, spring follows the rows, calm stops at 1, main has its own rects. */
static void check_glass(void)
{
    for (int k = 0; k < MENU_GLASS_KINDS; ++k) {
        const MenuGlass rest = menu_glass((MenuGlassKind)k, true, MENU_ENTER_TICKS - 1);
        const MenuGlass before = menu_glass((MenuGlassKind)k, false, -1);
        Test_Check(rest.x0 == 0.0f && rest.y0 == 0.0f && rest.x1 == 1.0f && rest.y1 == 1.0f &&
                       before.x0 == rest.x0 && before.y0 == rest.y0 && before.x1 == rest.x1 && before.y1 == rest.y1,
                   "a standing pane is its rest rect");
        const MenuGlass gone = menu_glass((MenuGlassKind)k, false, MENU_EXIT_TICKS);
        Test_Check(gone.x1 == gone.x0 && gone.y1 == gone.y0, "nothing is left after the exit");
    }
    for (int t = 0; t < MENU_ENTER_TICKS; ++t) {
        const MenuGlass spring = menu_glass(MENU_GLASS_SPRING, true, t), calm = menu_glass(MENU_GLASS_CALM, true, t);
        const MenuScale rows = menu_rows(true, t);
        Test_Check(near(spring.y1 - spring.y0, rows.y) && near(spring.x1 - spring.x0, rows.x) &&
                       near(spring.y0 + spring.y1, 1.0f),
                   "a spring pane grows with its rows about its centre");
        Test_Check(near(calm.y1 - calm.y0, fminf(rows.y, 1.0f)), "a calm pane never passes its size");
    }
    /* the main pane's measured rects, in percent of the picture: rest is 29.4 to 69.6 by 23.1 to 80.3 */
    const MenuGlass first = menu_glass(MENU_GLASS_MAIN, true, 0), grown = menu_glass(MENU_GLASS_MAIN, true, 3);
    Test_Check(near(29.4f + first.x0 * 40.2f, 35.9f) && near(29.4f + first.x1 * 40.2f, 63.2f) &&
                   near(23.1f + first.y0 * 57.2f, 49.8f) && near(23.1f + first.y1 * 57.2f, 53.4f),
               "the main pane starts as its measured line");
    Test_Check(near(23.1f + grown.y0 * 57.2f, 31.3f) && near(23.1f + grown.y1 * 57.2f, 80.5f),
               "the main pane does not grow about its own centre");
    static const float exit_height[3] = {47.7f, 24.6f, 3.6f};
    for (int t = 0; t < 3; ++t) {
        const MenuGlass out = menu_glass(MENU_GLASS_MAIN, false, t), calm = menu_glass(MENU_GLASS_CALM, false, t);
        Test_Check(near((out.y1 - out.y0) * 57.2f, exit_height[t]), "the main pane leaves by its own rects");
        Test_Check(near(calm.y1 - calm.y0, menu_rows(false, t).y), "a calm pane leaves with its rows");
    }
}

/** The doors in thirds, the late pictures in quarters after a wait, the sweeps as long as the original's. */
static void check_doors_late_and_sweeps(void)
{
    Test_Check(menu_door_offset(true, -1) == 1.0f && menu_door_offset(true, 0) == 1.0f && menu_door_offset(true, 1) == 1.0f,
               "the doors slide for two ticks out of the picture");
    Test_Check(near(menu_door_offset(true, 2), 2.0f / 3.0f) && near(menu_door_offset(true, 3), 1.0f / 3.0f) &&
                   menu_door_offset(true, 4) == 0.0f && MENU_DOOR_ENTER_TICKS == 5,
               "then they shut in three equal steps, four ticks after the slide began");
    Test_Check(near(menu_door_offset(false, 0), 1.0f / 3.0f) && near(menu_door_offset(false, 1), 2.0f / 3.0f) &&
                   menu_door_offset(false, 2) == 1.0f && menu_door_offset(false, MENU_DOOR_EXIT_TICKS) == 1.0f,
               "the doors part in three equal steps and are gone");
    for (int t = 0; t <= MENU_LATE_WAIT_TICKS; ++t)
        Test_Check(menu_late_alpha(t) == 0.0f, "the portraits wait 15 frames after the doors shut");
    for (int step = 1; step <= MENU_LATE_STEPS; ++step)
        Test_Check(menu_late_alpha(MENU_LATE_WAIT_TICKS + step) == 0.25f * (float)step, "then come in by quarters");
    Test_Check((MENU_LATE_WAIT_TICKS + MENU_LATE_STEPS) * 2 == 22, "and are whole 22 frames after the doors shut");

    static const int frames[MENU_SWEEP_KINDS] = {[MENU_SWEEP_MATCH] = 22, [MENU_SWEEP_TRIALS] = 36,
                                                 [MENU_SWEEP_PAUSE] = 20};
    for (int s = 0; s < MENU_SWEEP_KINDS; ++s) {
        const MenuSweep sweep = (MenuSweep)s;
        const double dark = menu_sweep_dark_seconds(sweep);
        Test_Check(fabs(dark * 60.0 - frames[s]) < 1e-9, "a sweep darkens for its measured frames");
        Test_Check(fabs(menu_sweep_seconds(sweep) - dark - 0.5) < 1e-12, "and then stands black for half a second");
        Test_Check(menu_sweep_picture(sweep, -1.0) == 0 && menu_sweep_picture(sweep, 0.0) == 0 &&
                       menu_sweep_picture(sweep, dark) == MENU_SWEEP_SOLID &&
                       menu_sweep_picture(sweep, dark + 9.0) == MENU_SWEEP_SOLID,
                   "a sweep runs from its first picture to solid black");
        for (int t = 1; t <= 120; ++t)
            Test_Check(menu_sweep_picture(sweep, t / 120.0) >= menu_sweep_picture(sweep, (t - 1) / 120.0),
                       "a sweep never lightens");
    }
}

/** The band: its size, its soft edges, where it starts and that it comes round again. */
static void check_band(void)
{
    Test_Check(menu_band_strength(-0.6f) == 0.0f && menu_band_strength(MENU_BAND_HEIGHT + 0.6f) == 0.0f &&
                   near(menu_band_strength(0.0f), 0.5f) && menu_band_strength(4.0f) == 1.0f &&
                   near(menu_band_strength(MENU_BAND_HEIGHT), 0.5f),
               "the band is flat between soft edges, 8.3 percent between its half points");
    Test_Check(menu_band_rise(MENU_GLASS_MAIN, 57.1f, 0) == 0.0f, "the main pane's band starts on its foot");
    Test_Check(near(menu_band_rise(MENU_GLASS_CALM, 57.1f, 0), 9.0f), "a calm pane's starts 9 percent up");
    Test_Check(near(menu_band_rise(MENU_GLASS_MAIN, 57.1f, 30), 5.55f), "it rises 5.55 percent a second");
    Test_Check(near(menu_band_rise(MENU_GLASS_MAIN, 57.1f, 10.5), 10.5f * MENU_BAND_SPEED), "it stands between two ticks too");
    const double turn = (double)ceilf((57.1f + MENU_BAND_HEIGHT + MENU_BAND_EDGE) / MENU_BAND_SPEED);
    Test_Check(menu_band_rise(MENU_GLASS_MAIN, 57.1f, turn) < MENU_BAND_SPEED, "it starts again once it has left the top");
}

/** A transition has one pose a tick, takes the measured ticks and ends where it should. */
static void check_transition(void)
{
    static const MwuiMotion motions[] = {MWUI_MOTION_SPRING, MWUI_MOTION_CALM, MWUI_MOTION_MAIN, MWUI_MOTION_DOORS};
    for (size_t m = 0; m < sizeof motions / sizeof motions[0]; ++m) {
        const bool doors = motions[m] == MWUI_MOTION_DOORS;
        MwuiTransition t;
        Test_Check(mwui_transition_init(&t, motions[m]) == MOTECH_OK, "a layer starts");
        (void)mwui_transition_open(&t);
        const int open = doors ? MWUI_DOOR_OPEN_TICKS : MWUI_OPEN_TICKS;
        for (int tick = 0; tick < open; ++tick) {
            (void)mwui_transition_step(&t);
            const MwuiPose pose = mwui_transition_pose(&t), again = mwui_transition_pose(&t);
            Test_Check(pose.rows.x == again.rows.x && pose.rows.y == again.rows.y, "a pose changes with the ticks alone");
            if (doors)
                Test_Check(near(pose.doors, 1.0f - menu_door_offset(true, tick)), "the doors stand at their step");
            else
                Test_Check(near(pose.rows.y, menu_rows(true, tick).y), "the rows stand at their tick");
        }
        Test_Check(t.page.phase == MOTECH_UI_OPEN, "the opening takes its measured ticks");
        (void)mwui_transition_close(&t);
        const int close = doors ? MWUI_DOOR_CLOSE_TICKS : MWUI_CLOSE_TICKS;
        for (int tick = 0; tick < close - 1; ++tick) {
            (void)mwui_transition_step(&t);
            const MwuiPose pose = mwui_transition_pose(&t);
            Test_Check(pose.visible, "a closing draws every picture of its exit");
            if (doors)
                Test_Check(near(pose.doors, 1.0f - menu_door_offset(false, tick)), "the doors part by their step");
            else
                Test_Check(near(pose.rows.x, menu_rows(false, tick).x) && near(pose.rows.y, menu_rows(false, tick).y),
                           "the rows leave by their tick");
        }
        (void)mwui_transition_step(&t);
        Test_Check(t.page.phase == MOTECH_UI_CLOSED && !mwui_transition_pose(&t).visible, "then nothing of it is left");
    }
}

/** The largest change of any number of a pose. */
static float apart(MwuiPose a, MwuiPose b)
{
    const float steps[] = {a.rows.x - b.rows.x,     a.rows.y - b.rows.y,     a.glass.x0 - b.glass.x0, a.glass.y0 - b.glass.y0,
                           a.glass.x1 - b.glass.x1, a.glass.y1 - b.glass.y1, a.doors - b.doors};
    float most = 0.0f;
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i)
        most = fmaxf(most, fabsf(steps[i]));
    return most;
}

/** A render between two ticks draws the blend of both: exact at the ticks, even between them, held at no render rate. */
static void check_blend(void)
{
    static const MwuiMotion motions[] = {MWUI_MOTION_SPRING, MWUI_MOTION_CALM, MWUI_MOTION_MAIN, MWUI_MOTION_DOORS};
    static const int renders[] = {2, 4, 33}; /* of one tick, at 60, 120 and 990 pictures a second */
    for (size_t m = 0; m < sizeof motions / sizeof motions[0]; ++m)
        for (size_t r = 0; r < sizeof renders / sizeof renders[0]; ++r) {
            MwuiTransition t;
            Test_Check(mwui_transition_init(&t, motions[m]) == MOTECH_OK, "a layer starts");
            (void)mwui_transition_open(&t);
            MwuiPose before = mwui_transition_pose(&t);
            while (t.page.phase != MOTECH_UI_CLOSED) {
                (void)mwui_transition_step(&t);
                const MwuiPose now = mwui_transition_pose(&t);
                const float step = apart(before, now);
                Test_Check(apart(mwui_pose_blend(before, now, 0.0), before) == 0.0f &&
                               apart(mwui_pose_blend(before, now, 1.0), now) == 0.0f,
                           "the blend is the measured pose at both ticks");
                MwuiPose last = before;
                for (int i = 1; i <= renders[r]; ++i) {
                    const MwuiPose shown = mwui_pose_blend(before, now, (double)i / (double)renders[r]);
                    Test_Check(fabsf(apart(shown, last) - step / (float)renders[r]) < 1e-4f,
                               "every render moves by its own even share of the tick");
                    last = shown;
                }
                before = now;
                if (t.page.phase == MOTECH_UI_OPEN)
                    (void)mwui_transition_close(&t);
            }
        }
    const MwuiPose shut = {.visible = false}, open = {.rows = {1.0f, 1.0f}, .doors = 1.0f, .visible = true, .moving = true};
    Test_Check(apart(mwui_pose_blend(shut, open, (double)NAN), shut) == 0.0f &&
                   apart(mwui_pose_blend(shut, open, -3.0), shut) == 0.0f && apart(mwui_pose_blend(shut, open, 9.0), open) == 0.0f,
               "a phase outside the tick is held to it");
    Test_Check(mwui_pose_blend(open, shut, 0.5).visible && mwui_pose_blend(open, shut, 0.5).moving &&
                   !mwui_pose_blend(open, shut, 1.0).visible,
               "what leaves is drawn until the tick that ends it");
}

/** A bad motion, the pause panel, a turn mid way and a closing before the first tick. */
static void check_lifecycle(void)
{
    MwuiTransition t;
    Test_Check(mwui_transition_init(&t, MWUI_MOTION_COUNT) == MOTECH_ERR_INVALID &&
                   mwui_transition_init(nullptr, MWUI_MOTION_SPRING) == MOTECH_ERR_INVALID,
               "an unknown motion and no transition are refused");
    mwui_transition_show(nullptr);
    Test_Check(mwui_transition_open(nullptr) == 0 && mwui_transition_close(nullptr) == 0 &&
                   mwui_transition_step(nullptr) == 0 && !mwui_transition_pose(nullptr).visible,
               "no transition does nothing");

    Test_Check(mwui_transition_init(&t, MWUI_MOTION_INSTANT) == MOTECH_OK &&
                   mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND,
               "an instant motion reports its opening, and the type of its screen decides whether that sounds");
    const MwuiPose open = mwui_transition_pose(&t);
    Test_Check(open.visible && !open.moving && open.rows.y == 1.0f && open.glass.y1 == 1.0f, "it is whole at once");
    Test_Check(mwui_transition_step(&t) == MWUI_EVENT_OPENED && mwui_transition_close(&t) == MWUI_EVENT_CLOSE_SOUND &&
                   !mwui_transition_pose(&t).visible && mwui_transition_step(&t) == MWUI_EVENT_CLOSED,
               "and leaves at once");

    Test_Check(mwui_transition_init(&t, MWUI_MOTION_DOORS) == MOTECH_OK, "doors start");
    (void)mwui_transition_open(&t);
    for (int tick = 0; tick <= MENU_DOOR_LEAD_TICKS; ++tick)
        (void)mwui_transition_step(&t);
    const float stood = mwui_transition_pose(&t).doors;
    Test_Check(near(stood, 1.0f / 3.0f), "the first picture has them a third in");
    (void)mwui_transition_close(&t);
    Test_Check(near(mwui_transition_pose(&t).doors, stood), "turning round does not jump");
    (void)mwui_transition_open(&t);
    Test_Check(near(mwui_transition_pose(&t).doors, stood), "nor does turning back");

    for (int motion = 0; motion < MWUI_MOTION_COUNT; ++motion) {
        Test_Check(mwui_transition_init(&t, (MwuiMotion)motion) == MOTECH_OK, "a known motion starts");
        (void)mwui_transition_open(&t);
        Test_Check(mwui_transition_close(&t) == MWUI_EVENT_CLOSE_SOUND, "a screen that never moved closes");
        Test_Check(mwui_transition_step(&t) == MWUI_EVENT_CLOSED && mwui_transition_step(&t) == 0, "and says so once");
    }
}

/**
 * Runs the menu motion checks.
 * @return 0 when every check passes
 */
int main(void)
{
    check_rows();
    check_glass();
    check_doors_late_and_sweeps();
    check_band();
    check_transition();
    check_blend();
    check_lifecycle();
    return 0;
}
