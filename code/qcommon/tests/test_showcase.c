/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The showcase timing: lighting switches, view passes, seat order and the looped track time. */
#include <stdio.h>

#include "qcommon/com_showcase.h"

static int failures;

/**
 * Records one check.
 * @param held Whether it held.
 * @param what What was checked.
 */
static void check(bool held, const char *what) {
    if (!held) {
        ++failures;
        (void)fprintf(stderr, "FAIL: %s\n", what);
    }
}

/** A thirty second match switches lighting every three seconds and passes the view every five. */
static void check_match(void) {
    Com_Showcase clock = {0};
    int switches = 0, passes = 0, lighting = -1;
    for (uint32_t frame = 0; frame < 900; ++frame) {
        const Com_ShowcaseStep step = Com_ShowcaseAdvance(&clock, COM_SHOWCASE_PLAY, 3, 5, 30);
        check(step.started == (frame == 0), "the first frame alone starts the scene");
        check(step.lighting == (int)((frame / 90) % 2), "the lighting alternates every ninety frames");
        check(step.pass_view == (frame != 0 && frame % 150 == 0), "the view passes every hundred and fifty frames");
        switches += lighting >= 0 && step.lighting != lighting;
        passes += step.pass_view;
        lighting = step.lighting;
    }
    check(switches == 9, "thirty seconds hold nine lighting switches");
    check(passes == 5, "thirty seconds hold five view passes");
}

/** The intro has no view to pass, a new scene starts again and no scene asks for nothing. */
static void check_scenes(void) {
    Com_Showcase clock = {0};
    for (int frame = 0; frame < 400; ++frame)
        check(!Com_ShowcaseAdvance(&clock, COM_SHOWCASE_INTRO, 3, 5, 30).pass_view, "the intro passes no view");
    Com_ShowcaseStep step = Com_ShowcaseAdvance(&clock, COM_SHOWCASE_PLAY, 3, 5, 30);
    check(step.started && step.lighting == 0 && clock.frame == 0, "a match after the intro starts baked");
    step = Com_ShowcaseAdvance(&clock, COM_SHOWCASE_NONE, 3, 5, 30);
    check(!step.started && step.lighting == -1 && !step.pass_view, "no scene asks for nothing");
    step = Com_ShowcaseAdvance(&clock, COM_SHOWCASE_PLAY, 0, 0, 30);
    check(step.started && step.lighting == -1 && !step.pass_view, "switched off cycles leave everything alone");
}

/** A looped intro holds its title for three seconds, fades it over half a second and never brings it back. */
static void check_title(void) {
    Com_Showcase clock = {0};
    check(Com_ShowcaseTitleAlpha(&clock, 30) == 255, "the title is full before the intro starts");
    int last = 255;
    for (uint32_t frame = 0; frame < 900; ++frame) {
        (void)Com_ShowcaseAdvance(&clock, COM_SHOWCASE_INTRO, 3, 0, 30);
        const int alpha = Com_ShowcaseTitleAlpha(&clock, 30);
        check(alpha <= last, "the title never comes back");
        check(frame > 90 || alpha == 255, "the title is full for three seconds");
        check(frame < 105 || alpha == 0, "the title is gone half a second later");
        check(frame <= 90 || frame >= 105 || (alpha > 0 && alpha < 255), "the title fades between the two");
        last = alpha;
    }
    (void)Com_ShowcaseAdvance(&clock, COM_SHOWCASE_PLAY, 3, 0, 30);
    check(Com_ShowcaseTitleAlpha(&clock, 30) == 255, "a match leaves its messages full");
}

/**
 * Picks the seat some steps lead to.
 * @param seats One bit for every seat.
 * @param current The seat with the view.
 * @param steps The steps asked for.
 * @return The seat.
 */
static int after(Com_SeatMask seats, int current, int steps) {
    Com_ViewAsk ask = {0};
    Com_ViewAskStep(&ask, steps);
    return Com_ViewAskPick(seats, current, &ask);
}

/** Seats are visited in rising order ahead and in falling order back, and both wrap. */
static void check_seats(void) {
    const uint32_t seats = (1U << 4U) | (1U << 5U) | (1U << 6U) | (1U << 7U);
    check(after(seats, 4, 1) == 5 && after(seats, 7, 1) == 4, "four bots take turns");
    check(after(seats, 5, -1) == 4 && after(seats, 4, -1) == 7, "and go back the same way");
    check(after(seats, 4, 3) == 7 && after(seats, 4, 4) == 4 && after(seats, 4, -6) == 6, "several presses add up");
    check(after(1U << 3U, 3, 1) == 3 && after(1U << 3U, 3, -1) == 3, "a lone seat keeps the view");
    check(after((1U << 31U) | 1U, 0, 1) == 31 && after((1U << 31U) | 1U, 0, -1) == 31 &&
              after((1U << 31U) | 1U, 31, 1) == 0,
          "the highest seat is found both ways");
    for (int last = 31; last < COM_SEAT_MAX; last += 1) {
        const Com_SeatMask ends = Com_SeatBit(last) | 1U;
        check(after(ends, 0, 1) == last && after(ends, 0, -1) == last && after(ends, last, 1) == 0, "so is every seat past 32");
    }
    check(after(0, 2, 1) == -1 && after(1U << 3U, 2, 1) == -1, "a view on no seat goes nowhere");
}

/** A seat asked for by number replaces the steps before it, takes the ones after it and must be one of the seats. */
static void check_asks(void) {
    const uint32_t seats = (1U << 1U) | (1U << 2U) | (1U << 5U);
    Com_ViewAsk ask = {0};
    check(!Com_ViewAsked(&ask), "nothing is asked at first");
    Com_ViewAskStep(&ask, 1);
    check(Com_ViewAsked(&ask), "a step is asked");
    Com_ViewAskStep(&ask, -1);
    check(!Com_ViewAsked(&ask), "a step there and back asks nothing");
    Com_ViewAskStep(&ask, 2);
    Com_ViewAskSeat(&ask, 5);
    check(Com_ViewAsked(&ask) && Com_ViewAskPick(seats, 1, &ask) == 5, "a seat replaces the steps before it");
    Com_ViewAskStep(&ask, 1);
    check(Com_ViewAskPick(seats, 2, &ask) == 1, "and the steps after it count from it");
    static const int absent[] = {-1, 0, 4, 32, 63, 64, 1000};
    for (size_t i = 0; i < sizeof absent / sizeof absent[0]; ++i) {
        Com_ViewAskSeat(&ask, absent[i]);
        check(Com_ViewAsked(&ask) && Com_ViewAskPick(seats, 1, &ask) == -1, "a seat with no bot is refused");
    }
}

/** A demo ends at its usual time, at the length asked for, or never while the view passes from bot to bot. */
static void check_demo(void) {
    check(!Com_ShowcaseDemoEnds(675.0f, 675.0f, 0, 0, 15.0f) && Com_ShowcaseDemoEnds(675.5f, 675.0f, 0, 0, 15.0f),
          "a plain demo ends after its usual 45 seconds");
    check(!Com_ShowcaseDemoEnds(900.5f, 675.0f, 0, 10, 15.0f) && !Com_ShowcaseDemoEnds(54000.0f, 675.0f, 0, 10, 15.0f),
          "a demo that passes its view has no end of its own");
    check(!Com_ShowcaseDemoEnds(900.0f, 675.0f, 60, 0, 15.0f) && Com_ShowcaseDemoEnds(900.5f, 675.0f, 60, 0, 15.0f),
          "a longer demo runs its own length");
    check(!Com_ShowcaseDemoEnds(150.0f, 675.0f, 10, 0, 15.0f) && Com_ShowcaseDemoEnds(150.5f, 675.0f, 10, 0, 15.0f),
          "a shorter demo runs its own length");
    check(Com_ShowcaseDemoEnds(900.5f, 675.0f, 60, 10, 15.0f), "the length ends a demo that passes its view too");
}

/** The looped track runs in, turns at both ends and never leaves them. */
static void check_bounce(void) {
    int direction = 0;
    float time = 0.0f;
    time = Com_ShowcaseBounce(time, 1.0f, 2.0f, 5.0f, &direction);
    check(time == 1.0f && direction == 1, "a time short of the track runs forward");
    static const float want[] = {2.0f, 3.0f, 4.0f, 5.0f, 4.0f, 3.0f, 2.0f, 3.0f};
    for (size_t i = 0; i < sizeof want / sizeof want[0]; ++i) {
        time = Com_ShowcaseBounce(time, 1.0f, 2.0f, 5.0f, &direction);
        check(time == want[i], "the track goes there and back");
    }
}

int main(void) {
    check_match();
    check_scenes();
    check_title();
    check_seats();
    check_asks();
    check_demo();
    check_bounce();
    return failures ? 1 : 0;
}
