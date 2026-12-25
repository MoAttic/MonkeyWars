/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The keyboard state machines: walk latch and speed, the weapon wheel key modes. No SDL, no timing. */
#include "input/in_keyboard.h"
#include <limits.h>
#include <stdio.h>

#include "test_matrix.h"

static int failures, checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    printf("FAIL %s:%d: %s\n", __func__, __LINE__, #x); ++failures; } } while (0)

static IN_KeyboardTuning tuning(void)
{
    IN_KeyboardTuning t;
    IN_KeyboardDefaults(&t);
    return t;
}

static void defaults(void)
{
    const IN_KeyboardTuning t = tuning();
    CHECK(IN_KeyboardValid(&t));
    CHECK(t.walk_mode == IN_WALK_HOLD && t.walk_speed == 50 && t.wheel_key == IN_WHEEL_KEY_HOLD);
    CHECK(t.wheel_pick == IN_WHEEL_PICK_MOUSE && t.wheel_cursor_speed == 8 && t.number_keys == 1);
    CHECK(t.wheel_select == IN_WHEEL_SELECT_RELEASE);
    CHECK(IN_WheelCursorGain(&t) == 1.f);
    IN_KeyboardTuning bad = t;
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
    IN_KeyboardTuning fast = t;
    fast.wheel_cursor_speed = 16;
    CHECK(IN_WheelCursorGain(&fast) == 2.f);
    fast.wheel_cursor_speed = 1;
    CHECK(IN_WheelCursorGain(&fast) == 0.125f);
}

static void walk_hold(void)
{
    IN_KeyboardTuning t = tuning();
    IN_WalkLatch w = {0};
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
    IN_KeyboardTuning t = tuning();
    t.walk_mode = IN_WALK_TOGGLE;
    IN_WalkLatch w = {0};
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 80);
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 40); /* press latches */
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 40); /* a held key does not flip it again */
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 40); /* release keeps it */
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 40);
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 80); /* next press unlatches */
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 80);
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 40);
    t.walk_mode = IN_WALK_HOLD; /* the caller resets the latch on a mode change, hold mode ignores it */
    w = (IN_WalkLatch){0};
    CHECK(IN_WalkLevel(&w, &t, 0, 80) == 80);
}

static IN_WheelStep step(IN_WheelKey *w, const IN_KeyboardTuning *t, int key, int click, int cancel)
{
    return IN_WheelKeyStep(w, t, key, click, cancel);
}

static void wheel_hold_release(void)
{
    const IN_KeyboardTuning t = tuning();
    IN_WheelKey w = {0};
    IN_WheelStep s = step(&w, &t, 0, 0, 0);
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
    IN_KeyboardTuning t = tuning();
    t.wheel_select = IN_WHEEL_SELECT_CLICK;
    IN_WheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    IN_WheelStep s = step(&w, &t, 1, 1, 0); /* the click picks */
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
    IN_KeyboardTuning t = tuning();
    t.wheel_key = IN_WHEEL_KEY_TOGGLE;
    IN_WheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    CHECK(step(&w, &t, 1, 0, 0).held); /* still down, no edge */
    CHECK(step(&w, &t, 0, 0, 0).held); /* release keeps it open */
    CHECK(step(&w, &t, 0, 0, 0).held);
    IN_WheelStep s = step(&w, &t, 1, 0, 0); /* second press picks */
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
    IN_KeyboardTuning t = tuning();
    IN_WheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    IN_WheelStep s = step(&w, &t, 1, 0, 1); /* escape in hold mode */
    CHECK(!s.held && s.cancel);
    CHECK(!step(&w, &t, 1, 0, 0).held); /* key still down: stays shut */
    CHECK(!step(&w, &t, 0, 0, 0).held);
    CHECK(step(&w, &t, 1, 0, 0).held);

    t.wheel_key = IN_WHEEL_KEY_OFF; /* turning it off while open closes it as a cancel */
    s = step(&w, &t, 1, 0, 0);
    CHECK(!s.held && s.cancel);
    s = step(&w, &t, 1, 0, 0);
    CHECK(!s.held && !s.cancel);
    CHECK(!step(&w, &t, 0, 0, 0).held);
    CHECK(!step(&w, &t, 1, 1, 0).held);
}

static void bad_tuning_and_large_run(void)
{
    IN_KeyboardTuning t = tuning();
    CHECK(!IN_KeyboardValid(NULL));
    IN_WalkLatch w = {0};
    CHECK(IN_WalkLevel(&w, &t, 1, INT_MAX) == INT_MAX / 2);
    CHECK(IN_WalkLevel(&w, &t, 1, INT_MIN) == INT_MIN / 2);
    t.walk_speed = INT_MAX; /* a speed out of range does not walk */
    CHECK(IN_WalkLevel(&w, &t, 1, 80) == 80);
}

/* One press held for a second latches the walk once at every rate, 37 Hz and 984 Hz included. */
static void press_is_one_edge_at_every_rate(void)
{
    IN_KeyboardTuning t = tuning();
    t.walk_mode = IN_WALK_TOGGLE;
    t.wheel_key = IN_WHEEL_KEY_TOGGLE;
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; ++r) {
        IN_WalkLatch w = {0};
        IN_WheelKey wheel = {0};
        for (unsigned i = 0; i < test_matrix_rates[r].hz; ++i) {
            CHECK(IN_WalkLevel(&w, &t, 1, 80) == 40);
            CHECK(step(&wheel, &t, 1, 0, 0).held);
        }
    }
}

int main(void)
{
    bad_tuning_and_large_run();
    press_is_one_edge_at_every_rate();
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
