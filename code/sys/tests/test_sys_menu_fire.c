/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The fire latch of the menu actions (sys/sys_menu_fire.h): a button already held or pressed when a
 * menu opens never fires until it is released and pressed again. This is the Escape of live
 * gameplay, bound to the pause menu open and the menu back at once: the pause menu must not take
 * its own opening press as a back. */
#include "sys/sys_menu_fire.h"

#include <stdio.h>

static int failures;
static void check(bool ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

/* One tick of the menus: closed ticks only track the latch, open ticks decide. Answers whether the
 * input was sent. */
static bool tick(bool *fired, bool menu_open, bool down, bool edge) {
    if (!menu_open) {
        sys_menu_hold(fired, down, edge);
        return false;
    }
    return sys_menu_fire(fired, down, edge);
}

static void escape_held_through_the_opening(void) {
    bool fired = false;
    check(!tick(&fired, false, true, true), "the press in live gameplay sends nothing to a menu");
    check(!tick(&fired, true, true, true),
          "the first tick of the open menu does not fire the held press");
    check(!tick(&fired, true, true, true),
          "the press edge staying set through the frame does not fire");
    check(!tick(&fired, true, true, false), "the button held on does not fire");
    check(!tick(&fired, true, false, false), "the release does not fire");
    check(tick(&fired, true, true, true), "a new press after the release fires");
    check(!tick(&fired, true, true, true), "the same press fires once");
    check(!tick(&fired, true, true, false), "a hold after the fire does not fire again");
}

static void tap_inside_one_frame(void) {
    bool fired = false;
    /* down and up again inside the frame: down false, edge true on the closed tick and the first
     * open tick */
    check(!tick(&fired, false, false, true), "a tap while the menu is closed sends nothing");
    check(!tick(&fired, true, false, true), "the same tap seen by the open menu does not fire");
    check(!tick(&fired, true, false, false), "the next tick clears the latch");
    check(tick(&fired, true, false, true), "a later tap fires");
}

static void held_button_closed_ticks(void) {
    bool fired = true;
    check(!tick(&fired, false, false, false), "an idle closed tick");
    check(!fired, "an action neither down nor pressed unlatches on a closed tick");
    sys_menu_hold(&fired, true, false);
    check(fired, "a held action latches on a closed tick");
    fired = false;
    sys_menu_hold(&fired, false, true);
    check(fired, "a pressed action latches on a closed tick");
}

static void menu_closed_while_held(void) {
    bool fired = false;
    check(tick(&fired, true, true, true), "a press in an open menu fires");
    check(!tick(&fired, false, true, false), "the menu closing on the press sends nothing");
    check(!tick(&fired, true, true, false),
          "the menu reopening under the held button does not fire");
    check(!tick(&fired, true, false, false), "the release does not fire");
    check(tick(&fired, true, true, true), "the next press fires");
}

/* A right click is a pointer back and the bound menu back at once: the page goes back once, not twice. */
static void click_sends_its_action_once(void) {
    check(sys_menu_clicked(MOTECH_POINTER_BACK) == 1u << (unsigned)IN_MENU_BACK, "a right click went back");
    check(sys_menu_clicked(MOTECH_POINTER_PRESS) == 1u << (unsigned)IN_MENU_CONFIRM, "a left click confirmed");
    check(sys_menu_clicked(MOTECH_POINTER_MOVE) == 0u && sys_menu_clicked(MOTECH_POINTER_RELEASE) == 0u &&
              sys_menu_clicked(MOTECH_POINTER_WHEEL) == 0u,
          "no other pointer event sends a menu action");
}

int main(void) {
    escape_held_through_the_opening();
    tap_inside_one_frame();
    held_button_closed_ticks();
    menu_closed_while_held();
    click_sends_its_action_once();
    if (failures)
        return 1;
    puts("sys_menu_fire ok");
    return 0;
}
