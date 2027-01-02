/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The slide of the drawer over a Trials map and the glide of the map under it: how long each takes, on which curve, how a slide
 * turns round, and that every stage of the map stands clear of the drawer in every shape of window.
 */
#include "ui/screens/trial_drawer.h"

#include <math.h>
#include <stdio.h>

#include "test_check.h"

/** A tick, the ticks of each slide and the pixels of a cell at 1080 lines. */
static constexpr double TICK = 1.0 / 60.0;
enum { TICKS_OUT = 12, TICKS_IN = 10, SECOND = 60 };
static constexpr float PIXELS = 1080.0f / 222.0f;

/** The columns of a page at 4:3, at 16:9, at 20:9 and at 21:9. */
static constexpr float SLIM = 296.0f, WIDE = 222.0f * 16.0f / 9.0f, PHONE = 222.0f * 20.0f / 9.0f, WIDER = 518.0f;

/** Puts the drawer away in a window whose size it knows, with a stage at the far left. */
static void start(float columns) {
    TrialDrawer_Shut();
    TrialDrawer_Clear(0.0f);
    (void)TrialDrawer_Step(TICK, columns);
    Test_Check(!TrialDrawer_IsOut() && !TrialDrawer_Shows(), "the drawer starts away");
    const TrialDrawerStep rest = TrialDrawer_Step(TICK, columns);
    Test_Check(!rest.moved && !rest.leaves && !rest.lands, "and a drawer at rest builds nothing");
}

/** The drawer slides out by the pixels the story gives for each second tick, in 12 ticks, and sounds once at each end. */
static void check_out(void) {
    static const float left[] = {365.0f, 211.0f, 108.0f, 46.0f, 14.0f, 2.0f, 0.0f}; /* pixels to go after 0, 2, 4 ... ticks */
    start(WIDE);
    TrialDrawer_Show(TRIAL_DRAWER_LIST);
    Test_Check(TrialDrawer_IsOut() && TrialDrawer_Shows(), "the strap sends it out");
    int leaves = 0, lands = 0;
    for (int tick = 0; tick <= TICKS_OUT; tick++) {
        if (tick % 2 == 0) {
            Test_Check(fabsf(TrialDrawer_Shift() * PIXELS - left[tick / 2]) <= 0.6f, "it is where the story has it");
        }
        Test_Check((TrialDrawer_Shift() == 0.0f) == (tick == TICKS_OUT), "it stands after 12 ticks and not before");
        if (tick < TICKS_OUT) {
            const TrialDrawerStep step = TrialDrawer_Step(TICK, WIDE);
            Test_Check(step.moved, "every tick of the slide builds the page");
            leaves += step.leaves;
            lands += step.lands;
        }
    }
    Test_Check(leaves == 1 && lands == 1 && !TrialDrawer_Step(TICK, WIDE).moved, "it leaves once, lands once and rests");
    TrialDrawer_Show(TRIAL_DRAWER_LIST);
    Test_Check(TrialDrawer_Shift() == 0.0f && !TrialDrawer_Step(TICK, WIDE).moved, "a drawer that is out stays where it is");
}

/** It slides in on a smoothstep in 10 ticks. */
static void check_in(void) {
    TrialDrawer_Hide();
    Test_Check(!TrialDrawer_IsOut() && TrialDrawer_Shows(), "back sends it in");
    for (int tick = 1; tick <= TICKS_IN; tick++) {
        const TrialDrawerStep step = TrialDrawer_Step(TICK, WIDE);
        const float t = (float)tick / (float)TICKS_IN;
        Test_Check(fabsf(TrialDrawer_Shift() - TRIAL_DRAWER_TRAVEL * t * t * (3.0f - 2.0f * t)) < 0.01f, "it starts and ends soft");
        Test_Check(step.leaves == (tick == 1) && step.lands == (tick == TICKS_IN), "and sounds at both ends");
        Test_Check(TrialDrawer_Shows() == (tick < TICKS_IN), "it is gone after 10 ticks and not before");
    }
}

/** A slide that turns round goes on from where it is, both ways, and never jumps. */
static void check_turn(void) {
    start(WIDE);
    TrialDrawer_Show(TRIAL_DRAWER_LIST);
    for (int turn = 0; turn < 6; turn++) {
        for (int tick = 0; tick < 3; tick++) {
            (void)TrialDrawer_Step(TICK, WIDE);
        }
        const float before = TrialDrawer_Shift();
        if (turn % 2 == 0) {
            TrialDrawer_Hide();
        } else {
            TrialDrawer_Show(TRIAL_DRAWER_LIST);
        }
        Test_Check(fabsf(TrialDrawer_Shift() - before) < 0.01f, "a turn moves nothing");
        (void)TrialDrawer_Step(TICK, WIDE);
        const float after = TrialDrawer_Shift();
        Test_Check(turn % 2 == 0 ? after > before : after < before, "and the next tick goes the other way");
        Test_Check(after >= 0.0f && after <= TRIAL_DRAWER_TRAVEL, "between the two ends");
    }
    TrialDrawer_Shut();
    Test_Check(!TrialDrawer_Shows() && TrialDrawer_Shift() == TRIAL_DRAWER_TRAVEL && TrialDrawer_Glide() == 0.0f, "a map that is left has it away at once");
}

/** Lets the map glide until it rests. */
static int rest(float columns) {
    int ticks = 0;
    while (TrialDrawer_Step(TICK, columns).moved) {
        ticks++;
        Test_Check(ticks < 4 * SECOND, "a glide ends");
    }
    return ticks;
}

/** The map glides as far as the chosen stage needs, at most 74 cells at 4:3, 24.7 at 16:9 and none at 20:9, and comes back with the drawer. */
static void check_glide(void) {
    static const struct {
        float columns, glide;
    } most[] = {{SLIM, 74.0f}, {WIDE, 24.67f}, {PHONE, 0.0f}, {WIDER, 0.0f}, {200.0f, 80.0f}};
    for (size_t i = 0; i < sizeof most / sizeof most[0]; i++) {
        const float columns = most[i].columns;
        start(columns);
        const float aside = 0.5f * (TrialDrawer_Columns() - 284.0f);
        TrialDrawer_Clear((float)TRIAL_DRAWER_REST + aside - 0.01f); /* a hair short of the edge, since the sum may round past it */
        Test_Check(!TrialDrawer_Step(TICK, columns).moved, "a step to a stage moves no map while the drawer is away");
        TrialDrawer_Clear(257.0f); /* the last column of the mission tree */
        (void)rest(columns);
        Test_Check(fabsf(TrialDrawer_Glide() - fmaxf(257.0f - (float)TRIAL_DRAWER_REST - aside, 0.0f)) < 0.02f, "but in a slim window, where it clears the edge of the drawer");
        TrialDrawer_Show(TRIAL_DRAWER_LIST);
        (void)rest(columns);
        Test_Check(fabsf(TrialDrawer_Glide() - most[i].glide) < 0.02f, "the longest glide is that of the story");
        TrialDrawer_Clear(131.0f); /* the first column */
        (void)rest(columns);
        Test_Check(TrialDrawer_Glide() == 0.0f, "a stage at the left brings the map back");
        for (float right = 134.0f; right <= 268.0f; right += 0.5f) { /* no stage is wider than 21 cells */
            const float wider = 0.5f * (TrialDrawer_Columns() - 284.0f);
            TrialDrawer_Clear(right);
            (void)rest(columns);
            const float ends = right - TrialDrawer_Glide() + wider, drawer = TRIAL_DRAWER_LEFT + 2.0f * wider;
            Test_Check(ends <= drawer - TRIAL_DRAWER_CLEAR + 0.01f, "every stage stands clear of the drawer");
            Test_Check(right - 21.0f - TrialDrawer_Glide() + wider >= 102.0f, "and of the left console");
        }
        TrialDrawer_Hide();
        TrialDrawer_Clear(249.0f);
        (void)rest(columns);
        Test_Check(TrialDrawer_Glide() == 0.0f && !TrialDrawer_Shows(), "with the drawer in, the map is in its place");
    }
}

/** The drawer takes what it holds as it comes out or where it stands, keeps it on its way in, and asks about a match and shows its arena in time. */
static void check_holds(void) {
    start(WIDE);
    TrialDrawer_Show(TRIAL_DRAWER_MATCH);
    Test_Check(TrialDrawer_Holds() == TRIAL_DRAWER_MATCH && TrialDrawer_Asks() && !TrialDrawer_ShowsArena(), "a match asks at once, and its arena waits for the slide");
    (void)rest(WIDE);
    Test_Check(TrialDrawer_ShowsArena(), "until the drawer stands");
    TrialDrawer_Show(TRIAL_DRAWER_LIST);
    Test_Check(TrialDrawer_IsOut() && TrialDrawer_Shift() == 0.0f && !TrialDrawer_Asks() && !TrialDrawer_ShowsArena(), "the list takes its place with no slide and asks nothing");
    TrialDrawer_Show(TRIAL_DRAWER_MATCH);
    TrialDrawer_Hide();
    Test_Check(TrialDrawer_Shows() && TrialDrawer_Holds() == TRIAL_DRAWER_MATCH && !TrialDrawer_Asks() && !TrialDrawer_ShowsArena(), "on its way in it has its words and asks no more");
}

/** A window that changes its width builds the page once, and the page is as wide as the window in every shape. */
static void check_window(void) {
    start(SLIM);
    Test_Check(TrialDrawer_Columns() == SLIM, "a page is as wide as its window");
    Test_Check(TrialDrawer_Step(TICK, WIDER).moved && !TrialDrawer_Step(TICK, WIDER).moved, "another window builds it once");
    Test_Check(TrialDrawer_Columns() == WIDER, "at 21:9 too");
    (void)TrialDrawer_Step(TICK, PHONE);
    Test_Check(TrialDrawer_Columns() == PHONE, "and at 20:9");
    (void)TrialDrawer_Step(TICK, WIDE);
    Test_Check(TrialDrawer_Columns() == WIDE, "and at 16:9");
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void) {
    check_out();
    check_in();
    check_turn();
    check_glide();
    check_holds();
    check_window();
    puts("trial_drawer: ok");
    return 0;
}
