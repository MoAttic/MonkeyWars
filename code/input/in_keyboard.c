/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_keyboard.h"

#include <stdint.h>

void IN_KeyboardDefaults(IN_KeyboardTuning *tuning)
{
    *tuning = (IN_KeyboardTuning){IN_WALK_HOLD, 50, IN_WHEEL_KEY_HOLD, IN_WHEEL_PICK_MOUSE, 8,
                                   IN_WHEEL_SELECT_RELEASE, 1};
}

static int in_range(int value, int low, int high) { return value >= low && value <= high; }

int IN_KeyboardValid(const IN_KeyboardTuning *t)
{
    return t && in_range(t->walk_mode, 0, 1) &&in_range(t->walk_speed, 25, 90) && in_range(t->wheel_key, 0, 2) &&
           in_range(t->wheel_pick, 0, 1) && in_range(t->wheel_cursor_speed, 1, 32) &&
           in_range(t->wheel_select, 0, 1) && in_range(t->number_keys, 0, 1);
}

int IN_WalkLevel(IN_WalkLatch *walk, const IN_KeyboardTuning *tuning, int down, int run)
{
    down = down != 0;
    if (tuning->walk_mode == IN_WALK_TOGGLE && down && !walk->down) walk->latched = !walk->latched;
    walk->down = down;
    const int walking = tuning->walk_mode == IN_WALK_TOGGLE ? walk->latched : down;
    if (!walking || !in_range(tuning->walk_speed, 25, 90)) return run;
    return (int)((int64_t)run * tuning->walk_speed / 100);
}

/* Closing: hold mode picks when the key is let go (or on a click when the click select is chosen, and a release
 * then cancels). Toggle mode picks on the second press or a click. Escape cancels in both. A close by click or
 * Escape keeps the wheel shut until the key is let go, so a held key does not open it again. */
IN_WheelStep IN_WheelKeyStep(IN_WheelKey *wheel, const IN_KeyboardTuning *tuning, int key, int click, int cancel)
{
    IN_WheelStep out = {0};
    const int edge = key && !wheel->key;
    const int toggle = tuning->wheel_key == IN_WHEEL_KEY_TOGGLE;
    wheel->key = key != 0;
    if (!key) wheel->blocked = 0;
    if (tuning->wheel_key == IN_WHEEL_KEY_OFF) {
        out.cancel = wheel->open;
        wheel->open = 0;
        return out;
    }
    if (!wheel->open) {
        if (toggle ? edge : (key && !wheel->blocked)) wheel->open = 1;
        out.held = wheel->open;
        return out;
    }
    if (cancel) {
        wheel->open = 0;
        out.cancel = 1;
        wheel->blocked = key != 0;
    } else if (click && (toggle || tuning->wheel_select == IN_WHEEL_SELECT_CLICK)) {
        wheel->open = 0;
        out.click_used = 1;
        wheel->blocked = key != 0;
    } else if (toggle ? edge : !key) {
        wheel->open = 0;
        out.cancel = !toggle && tuning->wheel_select == IN_WHEEL_SELECT_CLICK;
    }
    out.held = wheel->open;
    return out;
}

float IN_WheelCursorGain(const IN_KeyboardTuning *tuning)
{
    return (float)tuning->wheel_cursor_speed / 8.0f;
}
