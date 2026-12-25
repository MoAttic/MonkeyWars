/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The raw mouse look path: the MoTech late latch that carries the counts, the linear angle of a count, and the per player look
 * state of in_look.c. Every expected value is computed from the counts, never looked up. */
#include "input/in_look.h"
#include "input/in_look_host.h"

#include <math.h>
#include <stdio.h>

#include "test_check.h"
#include "test_matrix.h"

#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-9)
#define DEG(x) ((x) * 0.017453292519943295)

static const MoTechLookTune tune = {.yaw_per_count = 0.001, .pitch_per_count = 0.001, .invert_pitch = false};

static void latch_shows_the_newest_count_on_every_picture(void)
{
    MoTechLook latch = {0};
    MoTechLookOffset shown = {0};
    Test_Check(motech_look_picture(&latch, 1.0, &shown) == MOTECH_OK && shown.yaw == 0.0 && shown.pitch == 0.0,
               "a still mouse shows no offset");
    motech_look_add(&latch, &tune, 10.0, -2.0);
    motech_look_picture(&latch, 1.0, &shown);
    Test_Check(NEAR(shown.yaw, 0.010) && NEAR(shown.pitch, -0.002), "the first picture shows the count at once");
    motech_look_add(&latch, &tune, 5.0, 0.0);
    motech_look_picture(&latch, 1.0, &shown);
    Test_Check(NEAR(shown.yaw, 0.015), "the next picture adds the new count to the offset");
    motech_look_picture(&latch, 1.0, &shown);
    Test_Check(NEAR(shown.yaw, 0.015), "a picture with no new count keeps the offset");
    motech_look_add(&latch, &tune, 1.0, 0.0);
    motech_look_tick(&latch);
    motech_look_picture(&latch, 1.0, &shown);
    Test_Check(shown.yaw == 0.0 && shown.pitch == 0.0, "the tick's step holds every count, so the pose starts again from zero");
    Test_Check(motech_look_add(&latch, &tune, NAN, 1.0) != MOTECH_OK, "a bad count is refused");
    Test_Check(motech_look_add(&latch, &tune, 1.0, INFINITY) != MOTECH_OK, "an infinite count is refused");
    motech_look_picture(&latch, 1.0, &shown);
    Test_Check(shown.yaw == 0.0 && shown.pitch == 0.0, "a refused count leaves the latch unchanged");
}

/* A steady turn of one count a millisecond on a 30 Hz game, drawn at fps pictures a second the way frame.c does: the game's pose
 * glides from the last tick to the newest one with alpha, and the late offset rides on it. Returns the largest gap between
 * the camera step of one picture and the step the turn really took in that time, as a share of the real step, after warm up.
 * Time jumps in microseconds from one event to the next: a mouse report, a tick or a picture, in that order when they meet. */
static double camera_error(double fps, int carry_on)
{
    const long tick_us = 33333, mouse_us = 1000, run_us = 3000000;
    const double count = 0.0001; /* radians a millisecond */
    MoTechLook latch = {0};
    const MoTechLookTune unit = {.yaw_per_count = count, .pitch_per_count = count};
    double pose_prev = 0.0, pose_now = 0.0, since_tick = 0.0, camera_last = 0.0, worst = 0.0;
    long last_tick = 0, next_mouse = mouse_us, next_tick = tick_us, next_picture = 0, last_us = 0;
    int pictures = 0;
    for (long us = 0; us <= run_us;) {
        if (us == next_mouse) {
            motech_look_add(&latch, &unit, 1.0, 0.0);
            since_tick += count;
            next_mouse += mouse_us;
        }
        if (us == next_tick) {
            pose_prev = pose_now;
            pose_now += since_tick;
            since_tick = 0.0;
            motech_look_tick(&latch);
            if (!carry_on) latch.carry = (MoTechLookOffset){0};
            last_tick = us;
            next_tick += tick_us;
        }
        if (us == next_picture) {
            const double alpha = (double)(us - last_tick) / (double)tick_us;
            MoTechLookOffset late;
            motech_look_picture(&latch, alpha, &late);
            const double camera = pose_prev + (pose_now - pose_prev) * alpha + late.yaw;
            if (pictures > 4 * fps / 30 + 2) {
                const double real = count * (double)(us - last_us) / (double)mouse_us;
                /* The mouse reports in whole counts a millisecond, so a picture gap under four of them reads one count off. */
                const double err = fabs((camera - camera_last) - real) / (real > 4.0 * count ? real : 4.0 * count);
                if (err > worst) worst = err;
            }
            camera_last = camera;
            last_us = us;
            pictures++;
            next_picture = us + (long)(1000000.0 / fps);
        }
        const long next_input = next_mouse < next_tick ? next_mouse : next_tick;
        us = next_input < next_picture ? next_input : next_picture;
    }
    return worst;
}

static int tick_step_back(const TestMatrixRate *rate, void *user)
{
    (void)user;
    /* A rate under the 30 Hz tick draws less than one picture a tick, so there is no tick to step back across. */
    if (rate->hz < 30) return 0;
    const double with = camera_error((double)rate->hz, 1);
    const double without = camera_error((double)rate->hz, 0);
    char note[96];
    snprintf(note, sizeof note, "%s: the camera moves as the mouse does (error %.3f)", rate->label, with);
    Test_Check(with < 0.35, note);
    if (rate->hz >= 60) {
        snprintf(note, sizeof note, "%s: without the carry the camera steps back at the tick (error %.3f)", rate->label,
                 without);
        Test_Check(without > 0.9, note);
    }
    return 0;
}

static void the_camera_has_no_step_back_at_a_tick(void)
{
    Test_Check(TestMatrix_EachRate(tick_step_back, NULL) == 0, "every rate of the matrix passed");
}

static void the_carry_gives_way_as_alpha_rises(void)
{
    MoTechLook latch = {0};
    MoTechLookOffset shown;
    motech_look_add(&latch, &tune, 20.0, 10.0);
    motech_look_picture(&latch, 1.0, &shown);
    motech_look_tick(&latch);
    motech_look_picture(&latch, 0.0, &shown);
    Test_Check(NEAR(shown.yaw, 0.02) && NEAR(shown.pitch, 0.01), "the first picture after a tick keeps the offset of the last one");
    motech_look_picture(&latch, 0.5, &shown);
    Test_Check(NEAR(shown.yaw, 0.01) && NEAR(shown.pitch, 0.005), "half way the carry is half left");
    motech_look_add(&latch, &tune, 4.0, 0.0);
    motech_look_picture(&latch, 1.0, &shown);
    Test_Check(NEAR(shown.yaw, 0.004), "at alpha 1 only the counts since the tick are left");
    motech_look_tick(&latch);
    motech_look_tick(&latch);
    motech_look_picture(&latch, 0.0, &shown);
    Test_Check(NEAR(shown.yaw, 0.0), "a tick with no picture since the last one drops the older carry");
    motech_look_picture(&latch, NAN, &shown);
    Test_Check(NEAR(shown.yaw, 0.0), "a bad alpha reads as 1");
}

/* A count of units turns the view in a straight line: the angle of n counts is n times the angle of one, at any size. */
static void the_angle_of_a_count_is_linear(void)
{
    const double unit = DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT);
    const double counts[] = {1.0, 0.25, 7.0, 123.5, 6000.0, 1e-3};
    for (unsigned i = 0; i < sizeof counts / sizeof *counts; ++i) {
        const NativeMouseLook turn = IN_LookMouseAngles((NativeMouseLook){counts[i], counts[i]});
        Test_Check(NEAR(turn.x, counts[i] * unit), "yaw is the count times the angle of one count");
        Test_Check(NEAR(turn.y, -counts[i] * unit), "pitch is up for a count up, the same angle");
    }
    const NativeMouseLook bad = IN_LookMouseAngles((NativeMouseLook){NAN, 1.0});
    Test_Check(bad.x == 0.0 && bad.y == 0.0, "a count that is not finite turns nothing");
    Test_Check(IN_TurnSpringScaleNow() == 1.0f, "no turn damping reaches the marker spring");
}

static void state_hands_the_picture_the_count_before_the_tick(void)
{
    Test_Check(IN_LookScheme(0, 2), "scheme 2 for player 0");
    IN_LookClear(0);
    NativeMouseLook late = IN_LookLateOffset(0, 1.0);
    Test_Check(late.x == 0.0 && late.y == 0.0, "no motion, no late offset");
    /* 40 counts right and 20 up at sensitivity scale 1. y is down on the screen, so up is a negative count. */
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){40.0, -20.0});
    late = IN_LookLateOffset(0, 1.0);
    Test_Check(NEAR(late.x, 40.0 * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)) &&
                   NEAR(late.y, 20.0 * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)),
               "the picture turns right and up for a mouse moved right and up, before any game tick");
    NativeMouseLook any;
    Test_Check(IN_LookLatePrimary(&any, 1.0) && NEAR(any.x, late.x), "the renderer finds the player who moved");
    /* The game tick reads the same counts, then the pictures start from its pose. */
    const IN_ModernInput tick = IN_ModernInputRead(0);
    Test_Check(NEAR(tick.mouse.x, 40.0) && NEAR(tick.mouse.y, -20.0), "the tick step still holds the whole delta");
    Test_Check(NEAR(tick.turn.x, 40.0 * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)) &&
                   NEAR(tick.turn.y, 20.0 * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)),
               "the tick step turns the view by the same angle the picture showed");
    late = IN_LookLateOffset(0, 1.0);
    Test_Check(late.x == 0.0 && late.y == 0.0, "after the tick the late offset is zero, so a turn is never doubled");
    Test_Check(!IN_LookLatePrimary(&any, 1.0) && any.x == 0.0, "no player moved after the tick");
}

/* One second of a steady glide at a matrix rate: every frame's counts reach the late latch and the tick step, and the turn
 * the pictures show plus the turn of the ticks adds up to the count times the angle of one, with no loss at 37 Hz and 984 Hz. */
static int one_rate_flows(const TestMatrixRate *rate, void *user)
{
    (void)user;
    IN_LookClear(0);
    const double dt = TestMatrix_FrameSeconds(rate);
    const double per_frame = 900.0 * dt;
    double sent = 0.0, stepped = 0.0;
    for (unsigned i = 0; i < rate->hz; ++i) {
        IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){per_frame, -per_frame * 0.5});
        sent += per_frame;
        const NativeMouseLook late = IN_LookLateOffset(0, 1.0);
        Test_Check(late.x > 0.0 && late.y > 0.0, "every frame with motion shows an offset before the tick");
        if (i % 2) {
            const IN_ModernInput tick = IN_ModernInputRead(0);
            stepped += tick.mouse.x;
        }
    }
    const IN_ModernInput rest = IN_ModernInputRead(0);
    stepped += rest.mouse.x;
    Test_Check(NEAR(stepped, sent), rate->label);
    Test_Check(NEAR(IN_LookMouseAngles((NativeMouseLook){stepped, 0}).x, sent * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)),
               "the counts of a second turn the view by their angle at every rate");
    return 0;
}

static void counts_flow_linearly_at_every_rate(void)
{
    Test_Check(TestMatrix_EachRate(one_rate_flows, NULL) == 0, "every rate of the matrix passed");
}

static void a_blocked_tick_keeps_the_mouse(void)
{
    IN_LookClear(0);
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){12.0, 3.0});
    const IN_ModernInput blocked = IN_ModernInputRead(0);
    /* A cooldown or the weapon wheel stops the turn: the host hands the delta back instead of dropping it. */
    IN_LookDeferMouse(0, blocked.mouse);
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){1.0, 1.0});
    const IN_ModernInput freed = IN_ModernInputRead(0);
    Test_Check(NEAR(freed.mouse.x, 13.0) && NEAR(freed.mouse.y, 4.0), "the delta of the blocked tick turns the view when it frees");
    const IN_ModernInput after = IN_ModernInputRead(0);
    Test_Check(after.mouse.x == 0.0 && after.mouse.y == 0.0, "and is taken once");
    IN_LookDeferMouse(-1, (NativeMouseLook){1.0, 1.0});
    IN_LookDeferMouse(99, (NativeMouseLook){1.0, 1.0});
}

int main(void)
{
    latch_shows_the_newest_count_on_every_picture();
    the_camera_has_no_step_back_at_a_tick();
    the_carry_gives_way_as_alpha_rises();
    the_angle_of_a_count_is_linear();
    state_hands_the_picture_the_count_before_the_tick();
    counts_flow_linearly_at_every_rate();
    a_blocked_tick_keeps_the_mouse();
    return 0;
}
