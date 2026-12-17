/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The keyboard state machines: walk latch and speed, the weapon wheel key modes. No SDL, no timing. */
#include "../input/n64c_keyboard.h"
#include <stdio.h>

static int failures, checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    printf("FAIL %s:%d: %s\n", __func__, __LINE__, #x); ++failures; } } while (0)

static N64cKeyboardTuning tuning(void)
{
    N64cKeyboardTuning t;
    n64c_keyboard_defaults(&t);
    return t;
}

static void defaults(void)
{
    const N64cKeyboardTuning t = tuning();
    CHECK(n64c_keyboard_valid(&t));
    CHECK(t.walk_mode == N64C_WALK_HOLD && t.walk_speed == 50 && t.wheel_key == N64C_WHEEL_KEY_HOLD);
    CHECK(t.wheel_pick == N64C_WHEEL_PICK_MOUSE && t.wheel_cursor_speed == 8 && t.number_keys == 1);
    CHECK(t.wheel_select == N64C_WHEEL_SELECT_RELEASE);
    CHECK(n64c_wheel_cursor_gain(&t) == 1.f);
    N64cKeyboardTuning bad = t;
    bad.walk_speed = 24;
    CHECK(!n64c_keyboard_valid(&bad));
    bad = t;
    bad.walk_speed = 91;
    CHECK(!n64c_keyboard_valid(&bad));
    bad = t;
    bad.wheel_key = 3;
    CHECK(!n64c_keyboard_valid(&bad));
    bad = t;
    bad.wheel_cursor_speed = 0;
    CHECK(!n64c_keyboard_valid(&bad));
    bad.wheel_cursor_speed = 33;
    CHECK(!n64c_keyboard_valid(&bad));
    N64cKeyboardTuning fast = t;
    fast.wheel_cursor_speed = 16;
    CHECK(n64c_wheel_cursor_gain(&fast) == 2.f);
    fast.wheel_cursor_speed = 1;
    CHECK(n64c_wheel_cursor_gain(&fast) == 0.125f);
}

static void walk_hold(void)
{
    N64cKeyboardTuning t = tuning();
    N64cWalkLatch w = {0};
    CHECK(n64c_walk_level(&w, &t, 0, 80) == 80);
    CHECK(n64c_walk_level(&w, &t, 1, 80) == 40);
    CHECK(n64c_walk_level(&w, &t, 1, 80) == 40);
    CHECK(n64c_walk_level(&w, &t, 0, 80) == 80);
    t.walk_speed = 25;
    CHECK(n64c_walk_level(&w, &t, 1, 80) == 20);
    t.walk_speed = 90;
    CHECK(n64c_walk_level(&w, &t, 1, 80) == 72);
    t.walk_speed = 75;
    CHECK(n64c_walk_level(&w, &t, 1, 80) == 60);
}

static void walk_toggle(void)
{
    N64cKeyboardTuning t = tuning();
    t.walk_mode = N64C_WALK_TOGGLE;
    N64cWalkLatch w = {0};
    CHECK(n64c_walk_level(&w, &t, 0, 80) == 80);
    CHECK(n64c_walk_level(&w, &t, 1, 80) == 40); /* press latches */
    CHECK(n64c_walk_level(&w, &t, 1, 80) == 40); /* a held key does not flip it again */
    CHECK(n64c_walk_level(&w, &t, 0, 80) == 40); /* release keeps it */
    CHECK(n64c_walk_level(&w, &t, 0, 80) == 40);
    CHECK(n64c_walk_level(&w, &t, 1, 80) == 80); /* next press unlatches */
    CHECK(n64c_walk_level(&w, &t, 0, 80) == 80);
    CHECK(n64c_walk_level(&w, &t, 1, 80) == 40);
    t.walk_mode = N64C_WALK_HOLD; /* the caller resets the latch on a mode change, hold mode ignores it */
    w = (N64cWalkLatch){0};
    CHECK(n64c_walk_level(&w, &t, 0, 80) == 80);
}

static N64cWheelStep step(N64cWheelKey *w, const N64cKeyboardTuning *t, int key, int click, int cancel)
{
    return n64c_wheel_key_step(w, t, key, click, cancel);
}

static void wheel_hold_release(void)
{
    const N64cKeyboardTuning t = tuning();
    N64cWheelKey w = {0};
    N64cWheelStep s = step(&w, &t, 0, 0, 0);
    CHECK(!s.held && !s.cancel);
    s = step(&w, &t, 1, 0, 0);
    CHECK(s.held && !s.cancel && !s.click_used);
    s = step(&w, &t, 1, 0, 0);
    CHECK(s.held);
    s = step(&w, &t, 1, 1, 0); /* a click picks nothing on release select */
    CHECK(s.held && !s.click_used);
    s = step(&w, &t, 0, 0, 0); /* release picks */
    CHECK(!s.held && !s.cancel);
    s = step(&w, &t, 0, 0, 0);
    CHECK(!s.held && !s.cancel);
}

static void wheel_hold_click(void)
{
    N64cKeyboardTuning t = tuning();
    t.wheel_select = N64C_WHEEL_SELECT_CLICK;
    N64cWheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    N64cWheelStep s = step(&w, &t, 1, 1, 0); /* the click picks */
    CHECK(!s.held && !s.cancel && s.click_used);
    s = step(&w, &t, 1, 0, 0); /* key still down: stays shut */
    CHECK(!s.held);
    s = step(&w, &t, 0, 0, 0);
    CHECK(!s.held && !s.cancel);
    CHECK(step(&w, &t, 1, 0, 0).held); /* a new press opens again */
    s = step(&w, &t, 0, 0, 0); /* release without a click cancels */
    CHECK(!s.held && s.cancel);
}

static void wheel_toggle(void)
{
    N64cKeyboardTuning t = tuning();
    t.wheel_key = N64C_WHEEL_KEY_TOGGLE;
    N64cWheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    CHECK(step(&w, &t, 1, 0, 0).held); /* still down, no edge */
    CHECK(step(&w, &t, 0, 0, 0).held); /* release keeps it open */
    CHECK(step(&w, &t, 0, 0, 0).held);
    N64cWheelStep s = step(&w, &t, 1, 0, 0); /* second press picks */
    CHECK(!s.held && !s.cancel && !s.click_used);
    CHECK(!step(&w, &t, 1, 0, 0).held); /* held down: does not reopen */
    CHECK(!step(&w, &t, 0, 0, 0).held);

    CHECK(step(&w, &t, 1, 0, 0).held);
    CHECK(step(&w, &t, 0, 0, 0).held);
    s = step(&w, &t, 0, 1, 0); /* click picks */
    CHECK(!s.held && !s.cancel && s.click_used);

    CHECK(step(&w, &t, 1, 0, 0).held);
    CHECK(step(&w, &t, 0, 0, 0).held);
    s = step(&w, &t, 0, 0, 1); /* escape cancels */
    CHECK(!s.held && s.cancel && !s.click_used);
    CHECK(!step(&w, &t, 0, 0, 0).held);
}

static void wheel_cancel_and_off(void)
{
    N64cKeyboardTuning t = tuning();
    N64cWheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    N64cWheelStep s = step(&w, &t, 1, 0, 1); /* escape in hold mode */
    CHECK(!s.held && s.cancel);
    CHECK(!step(&w, &t, 1, 0, 0).held); /* key still down: stays shut */
    CHECK(!step(&w, &t, 0, 0, 0).held);
    CHECK(step(&w, &t, 1, 0, 0).held);

    t.wheel_key = N64C_WHEEL_KEY_OFF; /* turning it off while open closes it as a cancel */
    s = step(&w, &t, 1, 0, 0);
    CHECK(!s.held && s.cancel);
    s = step(&w, &t, 1, 0, 0);
    CHECK(!s.held && !s.cancel);
    CHECK(!step(&w, &t, 0, 0, 0).held);
    CHECK(!step(&w, &t, 1, 1, 0).held);
}

int main(void)
{
    defaults();
    walk_hold();
    walk_toggle();
    wheel_hold_release();
    wheel_hold_click();
    wheel_toggle();
    wheel_cancel_and_off();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
