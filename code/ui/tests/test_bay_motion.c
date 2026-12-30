/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_bay_motion.c
 * @brief The fighter bays slide open and shut in their own time, fade between menus of one width and jump where a menu asks for it.
 */
#include <math.h>

#include "../../../tests/test_check.h"
#include "../bay_extra.h"
#include "../bay_motion.h"

/** The step of most checks, fine enough for every rate the game ticks at. */
#define STEP (1.0 / 240.0)

/** The menus of the checks. */
enum { MENU_WIDE = 7, MENU_NARROW = 8, MENU_OTHER = 9 };

/**
 * Runs a motion to its end and checks that the width never turns back on the way.
 * @param bay the bays
 * @param step the length of a step
 * @return the seconds it took
 */
static double run(BayMotion *bay, double step)
{
    double seconds = 0.0;
    int before = bay_motion_width(bay);
    const int way = bay->to > before ? 1 : -1;
    while (bay_motion_step(bay, step)) {
        const int now = bay_motion_width(bay);
        Test_Check((now - before) * way >= 0 && now >= BAY_WIDTH_CLASSIC && now <= BAY_WIDTH_WIDE, "a slide goes one way and stays between its ends");
        before = now;
        seconds += step;
        Test_Check(seconds <= 1.0, "a motion ends");
    }
    return seconds;
}

/** A bay opens in 180 to 220 ms and closes in 140 to 180 ms, both seen on the way. */
static void check_slides(void)
{
    BayMotion bay = {0};
    Test_Check(bay_motion_width(&bay) == BAY_WIDTH_CLASSIC && !bay_motion_moves(&bay), "with no menu yet a bay is the cartridge's");
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_DOOR_SLIDE);
    Test_Check(bay_motion_width(&bay) == BAY_WIDTH_CLASSIC && bay_motion_moves(&bay), "the slide starts at the width before");
    Test_Check(bay_motion_step(&bay, 2.0 / 60.0) && bay_motion_width(&bay) > 130 && bay_motion_width(&bay) < BAY_WIDTH_WIDE, "opening starts fast");
    const double stood = bay.at;
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_DOOR_SLIDE);
    Test_Check(bay.at == stood, "a menu that is built again on the way starts nothing over");
    Test_Check(fabs(stood + run(&bay, STEP) - 0.2) <= STEP && bay_motion_width(&bay) == BAY_WIDTH_WIDE, "a bay opens in its time");
    Test_Check(!bay_motion_step(&bay, STEP), "a bay at rest does not move");

    bay_motion_aim(&bay, MENU_NARROW, BAY_WIDTH_CLASSIC, BAY_DOOR_SLIDE);
    Test_Check(bay_motion_step(&bay, 2.0 / 60.0) && bay_motion_width(&bay) > 170, "closing starts soft");
    const double begun = bay.at;
    Test_Check(fabs(begun + run(&bay, STEP) - 1.0 / 6.0) <= STEP && bay_motion_width(&bay) == BAY_WIDTH_CLASSIC, "a bay closes in its time");
    static const double steps[] = {1.0 / 30.0, 1.0 / 60.0, 1.0 / 144.0, 0.0123};
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i) {
        bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_DOOR_SLIDE);
        Test_Check(fabs(run(&bay, steps[i]) - 0.2) <= steps[i] + 1e-9, "a bay opens in its time at every step length");
        bay_motion_aim(&bay, MENU_NARROW, BAY_WIDTH_CLASSIC, BAY_DOOR_SLIDE);
        (void)run(&bay, steps[i]);
    }
    Test_Check(bay_motion_black(&bay) == 0, "a slide never blackens the picture");
}

/** A slide that turns around goes on from where it stands. */
static void check_turn(void)
{
    BayMotion bay = {0};
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_DOOR_SLIDE);
    (void)bay_motion_step(&bay, 4.0 / 60.0);
    const int now = bay_motion_width(&bay);
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_CLASSIC, BAY_DOOR_SLIDE);
    Test_Check(bay_motion_width(&bay) == now && now > BAY_WIDTH_CLASSIC, "the width does not jump");
    (void)run(&bay, STEP);
    Test_Check(bay_motion_width(&bay) == BAY_WIDTH_CLASSIC, "and ends where it was sent");
}

/** Two menus of one width change by a fade of about 130 ms with the pillars still, and a snap takes no time. */
static void check_fade_and_snap(void)
{
    BayMotion bay = {0};
    bay_motion_aim(&bay, MENU_NARROW, BAY_WIDTH_CLASSIC, BAY_CROSSFADE);
    Test_Check(!bay_motion_moves(&bay), "the first menu has nothing to fade from");
    bay_motion_aim(&bay, MENU_OTHER, BAY_WIDTH_CLASSIC, BAY_CROSSFADE);
    Test_Check(bay_motion_black(&bay) == 255, "the picture starts black");
    double seconds = 0.0;
    int before = 256;
    while (bay_motion_moves(&bay)) {
        Test_Check(bay_motion_black(&bay) < before && bay_motion_width(&bay) == BAY_WIDTH_CLASSIC, "it clears while the pillars stand");
        before = bay_motion_black(&bay);
        (void)bay_motion_step(&bay, STEP);
        seconds += STEP;
    }
    Test_Check(fabs(seconds - 8.0 / 60.0) <= STEP && bay_motion_black(&bay) == 0, "a fade takes its time");
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_SNAP);
    Test_Check(!bay_motion_moves(&bay) && bay_motion_width(&bay) == BAY_WIDTH_WIDE && bay_motion_black(&bay) == 0, "a snap is at once");
}

/** A picture that is not there yet keeps its bay black and as wide as it was, and the fade starts when it is there. */
static void check_hold(void)
{
    BayMotion bay = {0};
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_SNAP);
    Test_Check(bay_motion_hold(&bay) && bay_motion_black(&bay) == 255 && bay_motion_width(&bay) == BAY_WIDTH_WIDE, "the bay turns black");
    Test_Check(!bay_motion_hold(&bay) && bay_motion_black(&bay) == 255, "and stays so with nothing to build again");
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_SNAP);
    Test_Check(bay_motion_moves(&bay), "a page that builds again leaves the wait as it is");
    Test_Check(bay_motion_step(&bay, 4.0 / 60.0) && bay_motion_black(&bay) > 100 && bay_motion_black(&bay) < 155, "it is half clear at half its time");
    Test_Check(bay_motion_step(&bay, 4.0 / 60.0) && !bay_motion_moves(&bay) && bay_motion_black(&bay) == 0, "and whole at the end");
}

/** At every point of a slide the bay ends where its rack starts to show, and in a window with all the extra cells it stands still
 * while the rack comes out from under it. */
static void check_gives(void)
{
    static constexpr float NARROW = 34.0f, RACK = 33.0f;
    Test_Check(bay_motion_gives(BAY_WIDTH_CLASSIC) == 1.0f && bay_motion_gives(BAY_WIDTH_WIDE) == 0.0f,
               "bays with a rack beside them take every extra cell and bays over their racks none");
    for (int extra = 0; extra <= BAY_EXTRA_MOST; ++extra) {
        BayMotion bay = {0};
        bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_SNAP);
        bay_motion_aim(&bay, MENU_NARROW, BAY_WIDTH_CLASSIC, BAY_DOOR_SLIDE);
        float covered = RACK + 1.0f;
        do {
            const int percent = bay_motion_width(&bay);
            const float gives = bay_motion_gives(percent) * (float)extra;
            const float width = NARROW * (float)percent / 100.0f + gives, rack = NARROW + gives;
            Test_Check(width >= rack - 1e-3f && width - rack <= covered + 1e-3f, "a rack only comes out from under its bay");
            Test_Check(extra < BAY_EXTRA_MOST || fabsf(width - 2.0f * NARROW) < 1e-3f, "a bay that stays as wide stands still");
            covered = width - rack;
        } while (bay_motion_step(&bay, STEP));
        Test_Check(fabsf(covered) < 1e-3f, "and stands whole beside it at the end");
    }
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void)
{
    check_gives();
    check_slides();
    check_turn();
    check_fade_and_snap();
    check_hold();
    return 0;
}
