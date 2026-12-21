/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The keyboard state machines: walk latch and speed, the weapon wheel key modes. No SDL, no timing. */
#include "../../code/input/in_keyboard.h"
#include <stdio.h>

static int failures, checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    printf("FAIL %s:%d: %s\n", __func__, __LINE__, #x); ++failures; } } while (0)

static NativeKeyboardTuning tuning(void)
{
    NativeKeyboardTuning t;
    IN_KeyboardDefaults(&t);
    return t;
}

static void defaults(void)
{
    const NativeKeyboardTuning t = tuning();
    CHECK(IN_KeyboardValid(&t));
    CHECK(t.walk_mode == NATIVE_WALK_HOLD && t.walk_speed == 50 && t.wheel_key == NATIVE_WHEEL_KEY_HOLD);
    CHECK(t.wheel_pick == NATIVE_WHEEL_PICK_MOUSE && t.wheel_cursor_speed == 8 && t.number_keys == 1);
    CHECK(t.wheel_select == NATIVE_WHEEL_SELECT_RELEASE);
    CHECK(IN_WheelCursorGain(&t) == 1.f);
    NativeKeyboardTuning bad = t;
    bad.walk_speed = 24;
    CHECK(!IN_KeyboardValid(&bad));
    bad = t;
    bad.walk_speed = 91;
    CHECK(!IN_KeyboardValid(&bad));
    bad = t;
    bad.wheel_key = 3;
    CHECK(!IN_KeyboardValid(&bad));
    bad = t;
    bad.wheel_cursor_speed = 0;
    CHECK(!IN_KeyboardValid(&bad));
    bad.wheel_cursor_speed = 33;
    CHECK(!IN_KeyboardValid(&bad));
    NativeKeyboardTuning fast = t;
    fast.wheel_cursor_speed = 16;
    CHECK(IN_WheelCursorGain(&fast) == 2.f);
    fast.wheel_cursor_speed = 1;
    CHECK(IN_WheelCursorGain(&fast) == 0.125f);
}

static void walk_hold(void)
{
    NativeKeyboardTuning t = tuning();
    NativeWalkLatch w = {0};
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 80);
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 40);
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 40);
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 80);
    t.walk_speed = 25;
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 20);
    t.walk_speed = 90;
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 72);
    t.walk_speed = 75;
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 60);
}

static void walk_toggle(void)
{
    NativeKeyboardTuning t = tuning();
    t.walk_mode = NATIVE_WALK_TOGGLE;
    NativeWalkLatch w = {0};
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 80);
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 40); /* press latches */
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 40); /* a held key does not flip it again */
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 40); /* release keeps it */
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 40);
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 80); /* next press unlatches */
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 80);
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 40);
    t.walk_mode = NATIVE_WALK_HOLD; /* the caller resets the latch on a mode change, hold mode ignores it */
    w = (NativeWalkLatch){0};
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 80);
}

static NativeWheelStep step(NativeWheelKey *w, const NativeKeyboardTuning *t, int key, int click, int cancel)
{
    return IN_WheelKeyStep(w, t, key, click, cancel);
}

static void wheel_hold_release(void)
{
    const NativeKeyboardTuning t = tuning();
    NativeWheelKey w = {0};
    NativeWheelStep s = step(&w, &t, 0, 0, 0);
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
    NativeKeyboardTuning t = tuning();
    t.wheel_select = NATIVE_WHEEL_SELECT_CLICK;
    NativeWheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    NativeWheelStep s = step(&w, &t, 1, 1, 0); /* the click picks */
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
    NativeKeyboardTuning t = tuning();
    t.wheel_key = NATIVE_WHEEL_KEY_TOGGLE;
    NativeWheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    CHECK(step(&w, &t, 1, 0, 0).held); /* still down, no edge */
    CHECK(step(&w, &t, 0, 0, 0).held); /* release keeps it open */
    CHECK(step(&w, &t, 0, 0, 0).held);
    NativeWheelStep s = step(&w, &t, 1, 0, 0); /* second press picks */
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
    NativeKeyboardTuning t = tuning();
    NativeWheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    NativeWheelStep s = step(&w, &t, 1, 0, 1); /* escape in hold mode */
    CHECK(!s.held && s.cancel);
    CHECK(!step(&w, &t, 1, 0, 0).held); /* key still down: stays shut */
    CHECK(!step(&w, &t, 0, 0, 0).held);
    CHECK(step(&w, &t, 1, 0, 0).held);

    t.wheel_key = NATIVE_WHEEL_KEY_OFF; /* turning it off while open closes it as a cancel */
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
