/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_bay_motion.c
 * @brief The fighter bays slide open and shut in their own time, fade between menus of one width and jump where a menu asks for it.
 */
#include "../../../tests/test_check.h"
#include "../bay_motion.h"

/** The menus of the checks. */
enum { MENU_WIDE = 7, MENU_NARROW = 8, MENU_OTHER = 9 };

/**
 * Runs a motion to its end and checks that the width never turns back on the way.
 * @param bay the bays
 * @return the ticks it took
 */
static int run(BayMotion *bay)
{
    int ticks = 0, before = bay_motion_width(bay);
    const int way = bay->to > before ? 1 : -1;
    while (bay_motion_step(bay)) {
        const int now = bay_motion_width(bay);
        Test_Check((now - before) * way >= 0 && now >= BAY_WIDTH_CLASSIC && now <= BAY_WIDTH_WIDE, "a slide goes one way and stays between its ends");
        before = now;
        ++ticks;
        Test_Check(ticks <= 30, "a motion ends");
    }
    return ticks;
}

/** A bay opens in 180 to 220 ms and closes in 140 to 180 ms, both seen on the way. */
static void check_slides(void)
{
    BayMotion bay = {0};
    Test_Check(bay_motion_width(&bay) == BAY_WIDTH_CLASSIC && !bay_motion_moves(&bay), "with no menu yet a bay is the cartridge's");
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_DOOR_SLIDE);
    Test_Check(bay_motion_width(&bay) == BAY_WIDTH_CLASSIC && bay_motion_moves(&bay), "the slide starts at the width before");
    Test_Check(bay_motion_step(&bay) && bay_motion_width(&bay) > 130 && bay_motion_width(&bay) < BAY_WIDTH_WIDE, "opening starts fast");
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_DOOR_SLIDE);
    Test_Check(bay.tick == 1, "a menu that is built again on the way starts nothing over");
    const int open = 1 + run(&bay);
    Test_Check(open * 1000 / 30 >= 180 && open * 1000 / 30 <= 220 && bay_motion_width(&bay) == BAY_WIDTH_WIDE, "a bay opens in its time");
    Test_Check(!bay_motion_step(&bay), "a bay at rest does not move");

    bay_motion_aim(&bay, MENU_NARROW, BAY_WIDTH_CLASSIC, BAY_DOOR_SLIDE);
    Test_Check(bay_motion_step(&bay) && bay_motion_width(&bay) > 170, "closing starts soft");
    const int shut = 1 + run(&bay);
    Test_Check(shut * 1000 / 30 >= 140 && shut * 1000 / 30 <= 180 && bay_motion_width(&bay) == BAY_WIDTH_CLASSIC, "a bay closes in its time");
    Test_Check(bay_motion_black(&bay) == 0, "a slide never blackens the picture");
}

/** A slide that turns around goes on from where it stands. */
static void check_turn(void)
{
    BayMotion bay = {0};
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_DOOR_SLIDE);
    (void)bay_motion_step(&bay);
    (void)bay_motion_step(&bay);
    const int now = bay_motion_width(&bay);
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_CLASSIC, BAY_DOOR_SLIDE);
    Test_Check(bay_motion_width(&bay) == now && now > BAY_WIDTH_CLASSIC, "the width does not jump");
    (void)run(&bay);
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
    int ticks = 0, before = 256;
    while (bay_motion_moves(&bay)) {
        Test_Check(bay_motion_black(&bay) < before && bay_motion_width(&bay) == BAY_WIDTH_CLASSIC, "it clears while the pillars stand");
        before = bay_motion_black(&bay);
        (void)bay_motion_step(&bay);
        ++ticks;
    }
    Test_Check(ticks * 1000 / 30 >= 120 && ticks * 1000 / 30 <= 140 && bay_motion_black(&bay) == 0, "a fade takes its time");
    bay_motion_aim(&bay, MENU_WIDE, BAY_WIDTH_WIDE, BAY_SNAP);
    Test_Check(!bay_motion_moves(&bay) && bay_motion_width(&bay) == BAY_WIDTH_WIDE && bay_motion_black(&bay) == 0, "a snap is at once");
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void)
{
    check_slides();
    check_turn();
    check_fade_and_snap();
    return 0;
}
