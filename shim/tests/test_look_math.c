/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The raw mouse look path (GitHub 14): the late latch, the turn animation hysteresis and the pitch clamp, which are pure C in
 * n64c_look_math.h, and the per player look state of n64c_look.c that carries them. */
#include "../input/n64c_look.h"
#include "../input/n64c_look_host.h"

#include <math.h>
#include <stdio.h>

#include "test_check.h"

#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-9)
#define DEG(x) ((x) * 0.017453292519943295)

static void latch_shows_the_newest_count_on_every_picture(void)
{
    N64cLateLatch latch = {0};
    N64cLateOffset shown = n64c_late_latch_picture(&latch, 1.0);
    Test_Check(shown.x == 0.0 && shown.y == 0.0, "a still mouse shows no offset");
    n64c_late_latch_add(&latch, 0.010, -0.002);
    shown = n64c_late_latch_picture(&latch, 1.0);
    Test_Check(NEAR(shown.x, 0.010) && NEAR(shown.y, -0.002), "the first picture shows the count at once");
    /* Two more pictures before the tick: each one carries everything since the tick, no count twice and none lost. */
    n64c_late_latch_add(&latch, 0.005, 0.0);
    shown = n64c_late_latch_picture(&latch, 1.0);
    Test_Check(NEAR(shown.x, 0.015), "the next picture adds the new count to the offset");
    shown = n64c_late_latch_picture(&latch, 1.0);
    Test_Check(NEAR(shown.x, 0.015), "a picture with no new count keeps the offset");
    n64c_late_latch_add(&latch, 0.001, 0.0);
    n64c_late_latch_tick(&latch);
    shown = n64c_late_latch_picture(&latch, 1.0);
    Test_Check(shown.x == 0.0 && shown.y == 0.0, "the tick's step holds every count, so the pose starts again from zero");
    n64c_late_latch_add(&latch, NAN, 1.0);
    n64c_late_latch_add(&latch, 1.0, INFINITY);
    shown = n64c_late_latch_picture(&latch, 1.0);
    Test_Check(shown.x == 0.0 && shown.y == 0.0, "a bad count is dropped");
}

/* A steady turn of one count a millisecond on a 30 Hz game, drawn at fps pictures a second the way frame.c does: the game's pose
 * glides from the last tick to the newest one with alpha, and the late offset rides on it. Returns the largest gap between
 * the camera step of one picture and the step the turn really took in that time, as a share of the real step, after warm up. */
static double camera_error(int fps, int carry_on)
{
    const long tick_us = 33333, mouse_us = 1000, run_us = 3000000;
    const double count = 0.0001; /* radians a millisecond */
    N64cLateLatch latch = {0};
    double pose_prev = 0.0, pose_now = 0.0, since_tick = 0.0, camera_last = 0.0, worst = 0.0;
    long last_tick = 0, next_picture = 0, last_us = 0;
    int pictures = 0;
    for (long us = 0; us <= run_us; ++us) {
        if (us && us % mouse_us == 0) {
            n64c_late_latch_add(&latch, count, 0.0);
            since_tick += count;
        }
        if (us && us % tick_us == 0) {
            pose_prev = pose_now;
            pose_now += since_tick;
            since_tick = 0.0;
            n64c_late_latch_tick(&latch);
            if (!carry_on) latch.carry = (N64cLateOffset){0};
            last_tick = us;
        }
        if (us >= next_picture) {
            const double alpha = (double)(us - last_tick) / (double)tick_us;
            const N64cLateOffset late = n64c_late_latch_picture(&latch, alpha);
            const double camera = pose_prev + (pose_now - pose_prev) * alpha + late.x;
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
    }
    return worst;
}

static void the_camera_has_no_step_back_at_a_tick(void)
{
    /* 60 fps is two pictures to a tick, then the unlocked rates up to a thousand pictures a second. */
    static const int rates[] = {30, 60, 90, 120, 144, 240, 500, 1000};
    for (unsigned i = 0; i < sizeof rates / sizeof *rates; ++i) {
        const double with = camera_error(rates[i], 1);
        const double without = camera_error(rates[i], 0);
        char note[96];
        snprintf(note, sizeof note, "%d fps: the camera moves as the mouse does (error %.3f)", rates[i], with);
        Test_Check(with < 0.35, note);
        if (rates[i] >= 60) {
            snprintf(note, sizeof note, "%d fps: without the carry the camera steps back at the tick (error %.3f)",
                     rates[i], without);
            Test_Check(without > 0.9, note);
        }
    }
}

static void the_carry_gives_way_as_alpha_rises(void)
{
    N64cLateLatch latch = {0};
    n64c_late_latch_add(&latch, 0.02, 0.01);
    N64cLateOffset shown = n64c_late_latch_picture(&latch, 1.0);
    n64c_late_latch_tick(&latch);
    shown = n64c_late_latch_picture(&latch, 0.0);
    Test_Check(NEAR(shown.x, 0.02) && NEAR(shown.y, 0.01), "the first picture after a tick keeps the offset of the last one");
    shown = n64c_late_latch_picture(&latch, 0.5);
    Test_Check(NEAR(shown.x, 0.01) && NEAR(shown.y, 0.005), "half way the carry is half left");
    n64c_late_latch_add(&latch, 0.004, 0.0);
    shown = n64c_late_latch_picture(&latch, 1.0);
    Test_Check(NEAR(shown.x, 0.004), "at alpha 1 only the counts since the tick are left");
    /* Two ticks with no picture between them keep what was last shown. */
    n64c_late_latch_tick(&latch);
    n64c_late_latch_tick(&latch);
    shown = n64c_late_latch_picture(&latch, 0.0);
    Test_Check(NEAR(shown.x, 0.004), "a second tick with no picture loses nothing");
    shown = n64c_late_latch_picture(&latch, NAN);
    Test_Check(NEAR(shown.x, 0.0), "a bad alpha reads as 1");
}

static void state_hands_the_picture_the_count_before_the_tick(void)
{
    Test_Check(n64c_look_scheme(0, 2), "scheme 2 for player 0");
    n64c_look_clear(0);
    N64cMouseLook late = n64c_look_late_offset(0, 1.0);
    Test_Check(late.x == 0.0 && late.y == 0.0, "no motion, no late offset");
    /* 40 counts right and 20 up at sensitivity scale 1. y is down on the screen, so up is a negative count. */
    n64c_modern_input_sample(0, (N64cStick){0}, (N64cStick){0}, (N64cMouseLook){40.0, -20.0});
    late = n64c_look_late_offset(0, 1.0);
    Test_Check(NEAR(late.x, 40.0 * DEG(N64C_LOOK_MOUSE_DEGREES_PER_UNIT)) &&
                   NEAR(late.y, 20.0 * DEG(N64C_LOOK_MOUSE_DEGREES_PER_UNIT)),
               "the picture turns right and up for a mouse moved right and up, before any game tick");
    N64cMouseLook any;
    Test_Check(n64c_look_late_primary(&any, 1.0) && NEAR(any.x, late.x), "the renderer finds the player who moved");
    /* The game tick reads the same counts, then the pictures start from its pose. */
    const N64cModernInput tick = n64c_modern_input_read(0);
    Test_Check(NEAR(tick.mouse.x, 40.0) && NEAR(tick.mouse.y, -20.0), "the tick step still holds the whole delta");
    late = n64c_look_late_offset(0, 1.0);
    Test_Check(late.x == 0.0 && late.y == 0.0, "after the tick the late offset is zero, so a turn is never doubled");
    Test_Check(!n64c_look_late_primary(&any, 1.0) && any.x == 0.0, "no player moved after the tick");
}

static void a_blocked_tick_keeps_the_mouse(void)
{
    n64c_look_clear(0);
    n64c_modern_input_sample(0, (N64cStick){0}, (N64cStick){0}, (N64cMouseLook){12.0, 3.0});
    const N64cModernInput blocked = n64c_modern_input_read(0);
    /* A cooldown or the weapon wheel stops the turn: the host hands the delta back instead of dropping it. */
    n64c_look_defer_mouse(0, blocked.mouse);
    n64c_modern_input_sample(0, (N64cStick){0}, (N64cStick){0}, (N64cMouseLook){1.0, 1.0});
    const N64cModernInput freed = n64c_modern_input_read(0);
    Test_Check(NEAR(freed.mouse.x, 13.0) && NEAR(freed.mouse.y, 4.0), "the delta of the blocked tick turns the view when it frees");
    const N64cModernInput after = n64c_modern_input_read(0);
    Test_Check(after.mouse.x == 0.0 && after.mouse.y == 0.0, "and is taken once");
    n64c_look_defer_mouse(-1, (N64cMouseLook){1.0, 1.0});
    n64c_look_defer_mouse(99, (N64cMouseLook){1.0, 1.0});
}

/* The most a stable turn animation may change in a run of ticks. */
static int transitions(const float *steps, int count)
{
    N64cTurnTrack track = {0};
    int last = 0, changes = 0;
    for (int i = 0; i < count; ++i) {
        const int now = n64c_turn_track_update(&track, steps[i]);
        if (now != last) changes++;
        last = now;
    }
    return changes;
}

static void jitter_never_starts_a_turn_animation(void)
{
    /* Mouse noise of a hand at rest: a quarter degree either way, tick after tick. The raw change would cross one degree. */
    float steps[600];
    for (int i = 0; i < 600; ++i)
        steps[i] = (float)DEG((i * 7 % 5) * 0.12 - 0.24);
    Test_Check(transitions(steps, 600) == 0, "jitter around zero keeps the idle animation");
    /* A slow steady aim of half a degree a tick still reads as standing. */
    for (int i = 0; i < 600; ++i)
        steps[i] = (float)DEG(0.5 + (i % 2 ? 0.3 : -0.3));
    Test_Check(transitions(steps, 600) == 0, "a slow aim with jitter keeps the idle animation");
}

static void a_flick_starts_one_turn_and_ends_it_once(void)
{
    N64cTurnTrack track = {0};
    int starts = 0, ends = 0, last = 0, longest = 0, run = 0;
    /* An 80 degree flick in one tick, then nothing. */
    for (int i = 0; i < 40; ++i) {
        const int now = n64c_turn_track_update(&track, i == 3 ? (float)DEG(80.0) : 0.0f);
        starts += last == 0 && now != 0;
        ends += last != 0 && now == 0;
        run = now ? run + 1 : 0;
        longest = run > longest ? run : longest;
        last = now;
    }
    Test_Check(starts == 1 && ends == 1, "a flick is one turn animation, started once and ended once");
    Test_Check(longest > 1 && longest < 10, "and it ends within a few ticks, not never and not at once");
    Test_Check(last == 0, "idle at the end");
}

static void flicks_in_both_directions_do_not_restart_the_turn(void)
{
    /* Left and right flicks of any size, three ticks apart, then a long sweep. */
    float steps[400];
    for (int i = 0; i < 400; ++i) {
        steps[i] = 0.0f;
        if (i % 40 == 5) steps[i] = (float)DEG(60.0);
        if (i % 40 == 25) steps[i] = (float)DEG(-120.0);
    }
    /* 20 flicks, each a turn that starts and ends: the animation changes twice for each and never in between. */
    Test_Check(transitions(steps, 400) <= 20 * 4, "each flick costs at most the two switches of a turn and its reverse");
    /* A single direction held for a second at 2 degrees a tick stays one turn. */
    float sweep[30];
    for (int i = 0; i < 30; ++i) sweep[i] = (float)DEG(2.0);
    Test_Check(transitions(sweep, 30) == 1, "a held turn is one animation");
    /* A flick of a hundred times the cap reads the same as the cap. */
    N64cTurnTrack a = {0}, b = {0};
    n64c_turn_track_update(&a, N64C_TURN_STEP_CAP);
    n64c_turn_track_update(&b, 100.0f);
    Test_Check(a.rate == b.rate, "the turn rate is capped");
    n64c_turn_track_update(&b, NAN);
    Test_Check(isfinite(b.rate), "a bad heading change does not poison the rate");
}

static void the_edges_of_the_hysteresis_are_apart(void)
{
    const float between = (N64C_TURN_ENTER + N64C_TURN_EXIT) * 0.5f;
    N64cTurnTrack held = {.rate = between, .turning = 1};
    N64cTurnTrack idle = {.rate = between, .turning = 0};
    /* Feeding the step that holds the rate where it is: a turn in progress stays on, a standing player stays off. */
    Test_Check(n64c_turn_track_update(&held, between) == 1, "between the edges a turn in progress stays on");
    Test_Check(n64c_turn_track_update(&idle, between) == 0, "between the edges a standing player stays off");
    Test_Check(N64C_TURN_EXIT < N64C_TURN_ENTER, "the exit edge is below the enter edge");
}

static void spring_and_pitch_hold_on_a_flick(void)
{
    N64cTurnTrack rest = {0}, flick = {0};
    Test_Check(n64c_turn_spring_scale(&rest) == 1.0f, "the marker spring is whole at rest");
    n64c_turn_track_update(&flick, 10.0f);
    n64c_turn_track_update(&flick, 10.0f);
    n64c_turn_track_update(&flick, 10.0f);
    n64c_turn_track_update(&flick, 10.0f);
    const float scale = n64c_turn_spring_scale(&flick);
    Test_Check(scale < 0.7f && scale >= 1.0f / 3.0f - 1e-6f, "a flick eases the marker spring, never below a third");
    const float low = -1.0f, high = 0.9f;
    Test_Check(n64c_pitch_clamp(0.0f, 50.0, low, high) == high, "a flick up stops at the limit");
    Test_Check(n64c_pitch_clamp(0.0f, -50.0, low, high) == low, "a flick down stops at the limit");
    Test_Check(n64c_pitch_clamp(high, 1e-9, low, high) == high, "at the limit a tiny step stays there");
    Test_Check(NEAR(n64c_pitch_clamp(0.25f, 0.5, low, high), 0.75), "inside the range it adds");
    Test_Check(n64c_pitch_clamp(NAN, 0.5, low, high) == 0.5f, "a bad offset restarts from level");
    Test_Check(n64c_pitch_clamp(0.25f, INFINITY, low, high) == 0.25f, "a bad step changes nothing");
    Test_Check(n64c_turn_tracker(0) != NULL && n64c_turn_tracker(-1) == NULL && n64c_turn_tracker(4) == NULL,
               "a tracker for each player and no more");
    Test_Check(n64c_turn_spring_scale_now() <= 1.0f, "the marker reads one scale");
}

int main(void)
{
    latch_shows_the_newest_count_on_every_picture();
    the_camera_has_no_step_back_at_a_tick();
    the_carry_gives_way_as_alpha_rises();
    state_hands_the_picture_the_count_before_the_tick();
    a_blocked_tick_keeps_the_mouse();
    jitter_never_starts_a_turn_animation();
    a_flick_starts_one_turn_and_ends_it_once();
    flicks_in_both_directions_do_not_restart_the_turn();
    the_edges_of_the_hysteresis_are_apart();
    spring_and_pitch_hold_on_a_flick();
    return 0;
}
