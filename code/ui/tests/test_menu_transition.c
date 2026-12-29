/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_menu_transition.c
 * @brief The menu animations against their measure on the original, the run that plays them at every step length, and the
 *        sweeps to black.
 */
#include <math.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_menu_steps.h"
#include "../menu_transition.h"

/** Every way a screen comes and goes, by the pairs the screen types name. */
static const struct {
    const MenuAnim *in, *out;
} k_ways[] = {{&MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT},
              {&MENU_ANIM_CALM_IN, &MENU_ANIM_FOLD_OUT},
              {&MENU_ANIM_MAIN_IN, &MENU_ANIM_MAIN_OUT},
              {&MENU_ANIM_DOORS_IN, &MENU_ANIM_DOORS_OUT}};
enum { WAYS = (int)(sizeof k_ways / sizeof k_ways[0]) };

/** Tells whether two numbers agree to a thousandth. */
static bool near(float a, float b)
{
    return fabsf(a - b) < 1e-3f;
}

/** The pose of an animation at a picture of the original. */
static MenuPose at_picture(const MenuAnim *anim, int picture)
{
    return menu_anim_pose(anim, picture * MENU_STEP);
}

/** How many pictures of the original each way has, up to the one at rest or gone. */
enum { PICTURES_IN = 5, PICTURES_OUT = 5, PICTURES_DOORS_IN = 4, PICTURES_DOORS_OUT = 2 };

/** The rows of every pane: a line, then up to 1.2 for one picture, and down to nothing. The first picture comes with the sound,
 * and the port runs to it in one frame. */
static void check_rows(void)
{
    static const float in_x[PICTURES_IN + 1] = {0.667f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    static const float in_y[PICTURES_IN + 1] = {0.063f, 0.063f, 0.385f, 0.714f, 1.2f, 1.0f};
    static const float out_x[PICTURES_OUT + 1] = {1.0f, 1.0f, 1.0f, 0.667f, 0.333f, 0.0f};
    static const float out_y[PICTURES_OUT + 1] = {0.667f, 0.333f, 0.046f, 0.046f, 0.046f, 0.046f};
    for (int w = 0; w < WAYS; ++w) {
        if (k_ways[w].in->frame != MENU_FRAME_GLASS)
            continue;
        const MenuPose first_in = menu_anim_pose(k_ways[w].in, 1.0 / 60.0), first_out = menu_anim_pose(k_ways[w].out, 1.0 / 60.0);
        Test_Check(near(first_in.rows.x, in_x[0]) && near(first_in.rows.y, in_y[0]) && near(first_out.rows.x, out_x[0]) &&
                       near(first_out.rows.y, out_y[0]),
                   "the first picture is there one frame after the sound");
        for (int p = 1; p <= PICTURES_IN; ++p) {
            const MenuScale rows = at_picture(k_ways[w].in, p).rows;
            Test_Check(near(rows.x, in_x[p]) && near(rows.y, in_y[p]), "the rows come in with the original's");
        }
        for (int p = 1; p <= PICTURES_OUT; ++p) {
            const MenuScale rows = at_picture(k_ways[w].out, p).rows;
            Test_Check(near(rows.x, out_x[p]) && near(rows.y, out_y[p]), "the rows go out with the original's");
        }
        Test_Check(menu_anim_pose(k_ways[w].in, 8.5 / 60.0).rows.y == 1.2f, "the overshoot stands for a frame before it snaps back");
    }
}

/** The glass of each pane: spring follows the rows, calm stops at its size, the main menu has its own rects. */
static void check_glass(void)
{
    for (int p = 0; p <= PICTURES_IN; ++p) {
        const MenuPose spring = at_picture(&MENU_ANIM_SPRING_IN, p), calm = at_picture(&MENU_ANIM_CALM_IN, p);
        Test_Check(near(spring.glass.y1 - spring.glass.y0, spring.rows.y) && near(spring.glass.x1 - spring.glass.x0, spring.rows.x) &&
                       near(spring.glass.y0 + spring.glass.y1, 1.0f),
                   "a spring pane grows with its rows about its centre");
        Test_Check(near(calm.glass.y1 - calm.glass.y0, fminf(calm.rows.y, 1.0f)), "a calm pane never passes its size");
    }
    /* the rects of the main menu, in percent of the picture: rest is 29.4 to 69.6 by 23.1 to 80.3 */
    const MenuGlass first = menu_anim_pose(&MENU_ANIM_MAIN_IN, 1.0 / 60.0).glass, grown = at_picture(&MENU_ANIM_MAIN_IN, 3).glass;
    Test_Check(near(29.4f + first.x0 * 40.2f, 35.9f) && near(29.4f + first.x1 * 40.2f, 63.2f) &&
                   near(23.1f + first.y0 * 57.2f, 49.8f) && near(23.1f + first.y1 * 57.2f, 53.4f),
               "the main menu starts as its measured line");
    Test_Check(near(23.1f + grown.y0 * 57.2f, 31.3f) && near(23.1f + grown.y1 * 57.2f, 80.5f),
               "the main menu does not grow about its own centre");
    static const float out_height[] = {47.7f, 24.6f, 3.6f};
    for (int p = 0; p < 3; ++p) {
        const MenuGlass glass = menu_anim_pose(&MENU_ANIM_MAIN_OUT, p == 0 ? 1.0 / 60.0 : p * MENU_STEP).glass;
        Test_Check(near((glass.y1 - glass.y0) * 57.2f, out_height[p]), "the main menu leaves by its own rects");
    }
}

/** Every animation takes its measured time, starts and ends at exact numbers and holds them outside. */
static void check_ends(void)
{
    static const int in[WAYS] = {PICTURES_IN, PICTURES_IN, PICTURES_IN, PICTURES_DOORS_IN};
    static const int out[WAYS] = {PICTURES_OUT, PICTURES_OUT, PICTURES_OUT, PICTURES_DOORS_OUT};
    for (int w = 0; w < WAYS; ++w) {
        Test_Check(fabs(menu_anim_seconds(k_ways[w].in) - in[w] * MENU_STEP) < 1e-9 &&
                       fabs(menu_anim_seconds(k_ways[w].out) - out[w] * MENU_STEP) < 1e-9,
                   "a way takes its measured pictures");
        const MenuPose rest = menu_anim_pose(k_ways[w].in, 9.0), before = menu_anim_pose(k_ways[w].out, -1.0);
        Test_Check(rest.rows.x == 1.0f && rest.rows.y == 1.0f && rest.doors == 1.0f && rest.glass.x0 == 0.0f &&
                       rest.glass.y0 == 0.0f && rest.glass.x1 == 1.0f && rest.glass.y1 == 1.0f,
                   "a screen that came in stands at rest to the bit");
        Test_Check(memcmp(&rest, &before, sizeof rest) == 0, "and leaves from there");
    }
    Test_Check(MENU_ANIM_SPRING_IN.wait == MENU_BARE_SECONDS && fabs(MENU_BARE_SECONDS - 2.0 * MENU_STEP) < 1e-9 &&
                   MENU_ANIM_DOORS_IN.wait == 0.0,
               "a pane waits for the bare rock, steel does not");
    Test_Check(menu_anim_seconds(&MENU_ANIM_STILL) == 0.0 && menu_anim_pose(&MENU_ANIM_STILL, 0.0).rows.y == 1.0f,
               "a still screen is whole at once");
}

/** The doors slide evenly, and the late pictures come in evenly after their wait. */
static void check_doors_and_late(void)
{
    static const float in[PICTURES_DOORS_IN + 1] = {0.0f, 0.0f, 1.0f / 3.0f, 2.0f / 3.0f, 1.0f};
    for (int p = 0; p <= PICTURES_DOORS_IN; ++p)
        Test_Check(near(at_picture(&MENU_ANIM_DOORS_IN, p).doors, in[p]), "the doors shut in thirds after their lead");
    Test_Check(near(menu_anim_pose(&MENU_ANIM_DOORS_OUT, 1.0 / 60.0).doors, 2.0f / 3.0f) &&
                   near(at_picture(&MENU_ANIM_DOORS_OUT, 1).doors, 1.0f / 3.0f) && at_picture(&MENU_ANIM_DOORS_OUT, 2).doors == 0.0f,
               "and part in thirds, the first with the sound");
    enum { LATE = 11 };
    for (int p = 0; p <= LATE - 4; ++p)
        Test_Check(menu_late_share(p * MENU_STEP) < 1e-5f, "the portraits wait for 14 frames after the doors shut");
    for (int quarter = 1; quarter <= 4; ++quarter)
        Test_Check(near(menu_late_share((LATE - 4 + quarter) * MENU_STEP), 0.25f * (float)quarter), "then come in by quarters");
    Test_Check(fabs(MENU_LATE_SECONDS - LATE * MENU_STEP) < 1e-9 && fabs(MENU_ARENA_SECONDS - STEPS_ARENA * MENU_STEP) < 1e-9,
               "the portraits and the glass of an arena take their measured time");
}

/** The band: its size, its soft edges, where it starts and that it comes round again. */
static void check_band(void)
{
    Test_Check(menu_band_strength(-0.6f) == 0.0f && menu_band_strength(MENU_BAND_HEIGHT + 0.6f) == 0.0f &&
                   near(menu_band_strength(0.0f), 0.5f) && menu_band_strength(4.0f) == 1.0f &&
                   near(menu_band_strength(MENU_BAND_HEIGHT), 0.5f),
               "the band is flat between soft edges, 8.3 percent between its half points");
    Test_Check(MENU_ANIM_MAIN_IN.band && MENU_ANIM_CALM_IN.band && !MENU_ANIM_SPRING_IN.band && !MENU_ANIM_DOORS_IN.band,
               "the main menu and the results have a band");
    Test_Check(menu_band_rise(&MENU_ANIM_MAIN_IN, 57.1f, 0.0) == 0.0f, "the band of the main menu starts on its foot");
    Test_Check(near(menu_band_rise(&MENU_ANIM_CALM_IN, 57.1f, 0.0), 9.0f), "a calm pane's starts 9 percent up");
    Test_Check(near(menu_band_rise(&MENU_ANIM_MAIN_IN, 57.1f, 1.0), 5.55f) && near(menu_band_rise(&MENU_ANIM_MAIN_IN, 57.1f, 0.35), 1.9425f),
               "it rises 5.55 percent a second");
    const double round = (double)(57.1f + MENU_BAND_HEIGHT + MENU_BAND_EDGE) / MENU_BAND_SPEED;
    Test_Check(menu_band_rise(&MENU_ANIM_MAIN_IN, 57.1f, round + 0.01) < 0.1f, "it starts again once it has left the top");
}

/** The largest change of any number of a pose. */
static float apart(MenuPose a, MenuPose b)
{
    const float steps[] = {a.rows.x - b.rows.x,     a.rows.y - b.rows.y,     a.glass.x0 - b.glass.x0, a.glass.y0 - b.glass.y0,
                           a.glass.x1 - b.glass.x1, a.glass.y1 - b.glass.y1, a.doors - b.doors};
    float most = 0.0f;
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i)
        most = fmaxf(most, fabsf(steps[i]));
    return most;
}

/** Step lengths in seconds: engine ticks from 30 to 240 a second, render rates up to 1000, and uneven ones. */
static double step_of(int pace, int step)
{
    static const double even[] = {30.0, 60.0, 75.0, 90.0, 120.0, 144.0, 165.0, 240.0, 360.0, 1000.0};
    enum { EVEN = (int)(sizeof even / sizeof even[0]) };
    if (pace < EVEN)
        return 1.0 / even[pace];
    static const double uneven[] = {0.0031, 0.0174, 0.0009, 0.0083, 0.0412, 0.0061, 0.0127};
    return uneven[(step + pace) % (int)(sizeof uneven / sizeof uneven[0])];
}
enum { PACES = 12 };

/** A run stands where the time puts it, whatever the steps were, and no picture of it moves faster than its curve. */
static void check_every_rate(void)
{
    for (int w = 0; w < WAYS; ++w)
        for (int pace = 0; pace < PACES; ++pace) {
            MenuRun run;
            menu_run_init(&run, k_ways[w].in, k_ways[w].out);
            for (int way = 0; way < 2; ++way) {
                const MenuAnim *anim = way == 0 ? run.in : run.out;
                const double takes = menu_anim_seconds(anim);
                Test_Check(way == 0 ? menu_run_open(&run, MENU_SOUND_OPEN) : menu_run_close(&run, MENU_SOUND_CLOSE), "a way starts");
                double time = 0.0, heard = -1.0, ended = -1.0;
                MenuPose last = menu_run_view(&run, 0.0).pose;
                for (int step = 0; ended < 0.0 && step < 2000; ++step) {
                    const double seconds = step_of(pace, step);
                    const unsigned events = menu_run_step(&run, seconds);
                    time += seconds;
                    if ((events & ((unsigned)MWUI_EVENT_OPEN_SOUND | (unsigned)MWUI_EVENT_CLOSE_SOUND)) != 0u)
                        heard = heard < 0.0 ? time : 1e9;
                    if ((events & ((unsigned)MWUI_EVENT_OPENED | (unsigned)MWUI_EVENT_CLOSED)) != 0u)
                        ended = time;
                    /* Five renders of the step, from the step before to the newest one. */
                    for (int r = 1; r <= 5; ++r) {
                        const double lag = seconds * (1.0 - r / 5.0);
                        const MenuPose shown = menu_run_view(&run, lag).pose;
                        const MenuPose curve = menu_anim_pose(anim, time - lag);
                        const bool gone = way == 1 && time - lag >= takes - 2e-6;
                        Test_Check(gone || apart(shown, curve) < 1e-4f, "a render stands on the curve at its own time");
                        /* the steepest key is the first, which runs out to 0.667 of the width in a frame */
                        Test_Check(gone || apart(shown, last) <= 0.67f * (float)(seconds / 5.0 * 60.0) + 1e-4f,
                                   "no render jumps");
                        last = shown;
                    }
                }
                const double late = pace < PACES - 2 ? step_of(pace, 0) : 0.0412;
                Test_Check(ended > takes && ended <= takes + late + 1e-5, "a way ends on the first step past its time");
                Test_Check(heard == step_of(pace, 0), "it sounds once, on its first step");
            }
            Test_Check(!menu_run_view(&run, 0.0).visible && menu_run_step(&run, 1.0) == 0u, "then nothing of it is left");
        }
}

/** The still screen, a turn mid way, a render behind a turn and a closing before the first step. */
static void check_turns(void)
{
    MenuRun run;
    menu_run_init(&run, &MENU_ANIM_STILL, &MENU_ANIM_STILL);
    Test_Check(!menu_run_view(&run, 0.0).visible && menu_run_open(&run, MENU_SOUND_NONE) && !menu_run_open(&run, MENU_SOUND_NONE),
               "a still screen opens once");
    const MenuView open = menu_run_view(&run, 0.01);
    Test_Check(open.visible && !open.moving && open.pose.rows.y == 1.0f && open.pose.glass.y1 == 1.0f, "it is whole at once");
    Test_Check(menu_run_step(&run, 0.01) == ((unsigned)MWUI_EVENT_OPEN_SOUND | (unsigned)MWUI_EVENT_OPENED) &&
                   menu_run_close(&run, MENU_SOUND_NONE) && !menu_run_view(&run, 0.01).visible &&
                   menu_run_step(&run, 0.01) == ((unsigned)MWUI_EVENT_CLOSE_SOUND | (unsigned)MWUI_EVENT_CLOSED),
               "and leaves at once");

    for (int w = 0; w < WAYS; ++w) {
        /* The overshoot of a spring has no pose like it on the way out, so the turn is made on the way up to it. */
        for (double turn = 0.04; turn < 0.095; turn += 0.006) {
            menu_run_init(&run, k_ways[w].in, k_ways[w].out);
            (void)menu_run_open(&run, MENU_SOUND_OPEN);
            (void)menu_run_step(&run, turn);
            const MenuPose stood = menu_run_view(&run, 0.0).pose;
            Test_Check(menu_run_close(&run, MENU_SOUND_CLOSE), "a screen on its way in turns round");
            /* the main menu folds by other rects than it unfolds, so its nearest pose is a little off */
            const float room = k_ways[w].in == &MENU_ANIM_MAIN_IN ? 0.2f : 0.02f;
            Test_Check(apart(menu_run_view(&run, 0.0).pose, stood) <= room, "turning round does not jump");
            Test_Check(apart(menu_run_view(&run, 0.05).pose, menu_run_view(&run, 0.0).pose) == 0.0f,
                       "a render behind the turn shows no pose from before it");
            const MenuPose turned = menu_run_view(&run, 0.0).pose;
            Test_Check(menu_run_open(&run, MENU_SOUND_OPEN) && apart(menu_run_view(&run, 0.0).pose, turned) <= room,
                       "nor does turning back");
        }
        menu_run_init(&run, k_ways[w].in, k_ways[w].out);
        (void)menu_run_open(&run, MENU_SOUND_OPEN);
        Test_Check(menu_run_take_due(&run) == (unsigned)MWUI_EVENT_OPEN_SOUND && menu_run_take_due(&run) == 0u,
                   "a run hands over the sound it owes once");
        Test_Check(menu_run_close(&run, MENU_SOUND_CLOSE) && !menu_run_close(&run, MENU_SOUND_CLOSE) &&
                       !menu_run_view(&run, 0.05).visible,
                   "a screen that never moved is gone at once");
        Test_Check(menu_run_step(&run, 0.001) == ((unsigned)MWUI_EVENT_CLOSE_SOUND | (unsigned)MWUI_EVENT_CLOSED) &&
                       menu_run_step(&run, 0.001) == 0u,
                   "and says so once");
        menu_run_show(&run);
        Test_Check(menu_run_step(&run, 0.001) == 0u && menu_run_view(&run, 0.001).pose.rows.y == 1.0f &&
                       menu_late_share(menu_run_after(&run)) == 1.0f,
                   "a screen that is shown stands with every picture in and says nothing");
    }
}

/** How dark a sweep is: its picture and the share of the next one. */
static double darkness(MenuSweepLook look)
{
    return look.picture + (double)look.next;
}

/** A sweep reaches each picture when the original does, moves on between them and holds its black for half a second. */
static void check_sweeps(void)
{
    /* The picture of each 1/30 s of the original. A picture is reached when the original first shows it. */
    static const struct {
        int count, pictures[18];
    } film[MENU_SWEEP_KINDS] = {[MENU_SWEEP_MATCH] = {11, {0, 0, 0, 2, 2, 3, 3, 4, 4, 4, 5}},
                                [MENU_SWEEP_TRIALS] = {18, {0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 5}},
                                [MENU_SWEEP_PAUSE] = {10, {0, 1, 1, 2, 3, 4, 4, 4, 5, 6}}};
    for (int s = 0; s < MENU_SWEEP_KINDS; ++s) {
        const MenuSweep sweep = (MenuSweep)s;
        const double dark = menu_sweep_dark_seconds(sweep);
        Test_Check(fabs(dark - film[s].count * MENU_STEP) < 1e-9, "a sweep darkens for its measured time");
        Test_Check(fabs(menu_sweep_seconds(sweep) - dark - 0.5) < 1e-12, "and then stands black for half a second");
        for (int p = 0; p < film[s].count; ++p) {
            if (p > 0 && film[s].pictures[p] == film[s].pictures[p - 1])
                continue;
            const MenuSweepLook look = menu_sweep_look(sweep, p * MENU_STEP);
            Test_Check(look.picture == film[s].pictures[p] && look.next < 1e-4f, "a picture is reached with the original's");
        }
        Test_Check(darkness(menu_sweep_look(sweep, -1.0)) == 0.0 && menu_sweep_look(sweep, dark).picture == MENU_SWEEP_SOLID &&
                       darkness(menu_sweep_look(sweep, dark + 9.0)) == MENU_SWEEP_SOLID,
                   "a sweep runs from its first picture to solid black");
        double last = 0.0;
        for (int t = 1; t < (int)(dark * 1000.0); ++t) {
            const double now = darkness(menu_sweep_look(sweep, t / 1000.0));
            Test_Check(now > last && now - last < 0.25, "a sweep darkens on every render, a little at a time");
            last = now;
        }
    }
}

/** Each cover has a sweep of its own, which ends after the same time at every rate and keeps its black until it is lifted. */
static void check_covers(void)
{
    for (int pace = 0; pace < PACES; ++pace) {
        const double takes = menu_sweep_seconds(MENU_SWEEP_TRIALS);
        Test_Check(menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_IDLE && menu_sweep_step(MENU_COVER_MATCH, 9.0) == MENU_SWEEP_IDLE,
                   "an idle cover has no sweep to step");
        Test_Check(menu_sweep_start(MENU_COVER_MATCH, MENU_SWEEP_TRIALS) && !menu_sweep_start(MENU_COVER_MATCH, MENU_SWEEP_PAUSE),
                   "a cover takes one sweep");
        Test_Check(menu_sweep_stage(MENU_COVER_RESULTS) == MENU_SWEEP_IDLE, "and leaves the other covers alone");
        double time = 0.0, step = 0.0;
        for (int i = 0; menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS && i < 4000; ++i) {
            step = step_of(pace, i);
            time += step;
            (void)menu_sweep_step(MENU_COVER_MATCH, step);
            menu_lag_set(step * 0.25);
            Test_Check(fabs(darkness(menu_sweep_shown(MENU_COVER_MATCH)) - darkness(menu_sweep_look(MENU_SWEEP_TRIALS, time - step * 0.25))) < 1e-4,
                       "a render shows the sweep at its own time");
        }
        menu_lag_set(0.0);
        Test_Check(time >= takes - 1e-5 && time < takes + step + 1e-5, "it is over on the step its time is up");
        Test_Check(menu_sweep_step(MENU_COVER_MATCH, 1.0) == MENU_SWEEP_OVER && menu_sweep_shown(MENU_COVER_MATCH).picture == MENU_SWEEP_SOLID,
                   "and its black stands");
        menu_sweep_reset(MENU_COVER_MATCH);
        Test_Check(menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_IDLE && menu_sweep_shown(MENU_COVER_MATCH).picture == MENU_SWEEP_SOLID,
                   "a lifted cover is black in the picture that still draws it");
    }
}

/** A list of sounds keeps their order and each of them once, and has room for all. */
static void check_sounds(void)
{
    static const MenuSound all[] = {MENU_SOUND_LEVEL, MENU_SOUND_TICK,  MENU_SOUND_STATIC, MENU_SOUND_CLOSE,   MENU_SOUND_OPEN,
                                    MENU_SOUND_SLIDE, MENU_SOUND_LAND,  MENU_SOUND_ITEM,   MENU_SOUND_STRAP,   MENU_SOUND_PLACE,
                                    MENU_SOUND_MEDAL, MENU_SOUND_FIGHTER, MENU_SOUND_BOT,  MENU_SOUND_TURN,    MENU_SOUND_WHOOSH};
    MenuSounds sounds = {.count = 0};
    for (int twice = 0; twice < 2; ++twice)
        for (size_t i = 0; i < sizeof all / sizeof all[0]; ++i) {
            menu_sounds_add(&sounds, all[i]);
            menu_sounds_add(&sounds, MENU_SOUND_NONE);
        }
    Test_Check(sizeof all / sizeof all[0] == MENU_SOUNDS_MOST && sounds.count == MENU_SOUNDS_MOST &&
                   memcmp(sounds.sound, all, sizeof all) == 0,
               "every sound is kept once, in order, and silence never");
}

/** The lag of a render is a time behind the newest step. */
static void check_lag(void)
{
    menu_lag_set(0.004);
    Test_Check(menu_lag() == 0.004, "the lag is kept");
    menu_lag_set(-1.0);
    Test_Check(menu_lag() == 0.0, "no render stands ahead of the newest step");
    menu_lag_set((double)NAN);
    Test_Check(menu_lag() == 0.0, "a lag that is no number is none");
}

/**
 * Runs the checks of the transition contract.
 * @return 0 when every check passes
 */
int main(void)
{
    check_rows();
    check_glass();
    check_ends();
    check_doors_and_late();
    check_band();
    check_every_rate();
    check_turns();
    check_sweeps();
    check_covers();
    check_sounds();
    check_lag();
    return 0;
}
