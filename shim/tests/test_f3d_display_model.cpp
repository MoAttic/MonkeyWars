// SPDX-License-Identifier: GPL-3.0-or-later
// The monitor model: which state the Monitor row is in for each window mode and display count, where a saved monitor
// that is no longer connected goes, and what Fullscreen and Borderless Window cover.
#include "../fast3d/f3d_display.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(EXIT_FAILURE);
    }
}

static F3dDisplayList two_displays()
{
    F3dDisplayList list{};
    f3d_display_add(&list, 11, "Left Panel", -1920, 0, 1920, 1080, false);
    f3d_display_add(&list, 12, "Main Panel", 0, 0, 2560, 1440, true);
    return list;
}

static void monitor_row_states()
{
    // Windowed: greyed whatever the count, the user drags the window freely.
    check(f3d_monitor_row_state(F3D_WINDOW_WINDOWED, 2, true) == F3D_MONITOR_GREYED, "windowed greys the monitor row");
    check(f3d_monitor_row_state(F3D_WINDOW_WINDOWED, 4, true) == F3D_MONITOR_GREYED, "windowed with four displays is greyed");
    check(f3d_monitor_row_state(F3D_WINDOW_BORDERLESS, 2, true) == F3D_MONITOR_ACTIVE, "borderless ungreys the monitor row");
    check(f3d_monitor_row_state(F3D_WINDOW_FULLSCREEN, 2, true) == F3D_MONITOR_ACTIVE, "fullscreen ungreys the monitor row");
    check(f3d_monitor_row_state(F3D_WINDOW_FULLSCREEN, 3, true) == F3D_MONITOR_ACTIVE, "fullscreen with three displays is active");
    // One display: nothing to iterate, greyed in every mode.
    check(f3d_monitor_row_state(F3D_WINDOW_BORDERLESS, 1, true) == F3D_MONITOR_GREYED, "borderless on a single display is greyed");
    check(f3d_monitor_row_state(F3D_WINDOW_FULLSCREEN, 1, true) == F3D_MONITOR_GREYED, "fullscreen on a single display is greyed");
    check(f3d_monitor_row_state(F3D_WINDOW_FULLSCREEN, 0, true) == F3D_MONITOR_GREYED, "no display is greyed");
    // A host that cannot move windows between displays (Android) is greyed in every mode.
    check(f3d_monitor_row_state(F3D_WINDOW_FULLSCREEN, 2, false) == F3D_MONITOR_GREYED, "a host without monitor selection is greyed");
    check(f3d_monitor_row_state(F3D_WINDOW_BORDERLESS, 2, false) == F3D_MONITOR_GREYED, "borderless without host selection is greyed");
}

static void disconnected_display_falls_back_to_primary()
{
    const F3dDisplayList list = two_displays();
    check(f3d_display_primary(&list) == 1, "the primary is the display marked primary");
    check(f3d_display_resolve(&list, 0) == 0, "a connected display is kept");
    check(f3d_display_resolve(&list, 1) == 1, "the last connected display is kept");
    check(f3d_display_resolve(&list, 2) == 1, "a display past the connected ones falls back to the primary");
    check(f3d_display_resolve(&list, 7) == 1, "a long unplugged display falls back to the primary");
    check(f3d_display_resolve(&list, -1) == 1, "a negative index falls back to the primary");
    check(f3d_display_missing(&list, 2) && !f3d_display_missing(&list, 1), "a saved display past the list is reported missing");

    F3dDisplayList unmarked{};
    f3d_display_add(&unmarked, 1, "A", 0, 0, 800, 600, false);
    f3d_display_add(&unmarked, 2, "B", 800, 0, 800, 600, false);
    check(f3d_display_primary(&unmarked) == 0, "with none marked the first display is the primary");
    F3dDisplayList none{};
    check(f3d_display_primary(&none) == -1 && f3d_display_resolve(&none, 0) == -1, "no display has no primary and resolves to none");
}

static void stepping_and_bounds()
{
    const F3dDisplayList list = two_displays();
    check(f3d_display_step(&list, 0, 1) == 1, "stepping right moves to the next display");
    check(f3d_display_step(&list, 1, 1) == 0, "stepping past the last wraps to the first");
    check(f3d_display_step(&list, 0, -1) == 1, "stepping left from the first wraps to the last");
    check(f3d_display_step(&list, 5, 1) == 0, "stepping from a missing display starts at the primary");

    int x, y, w, h;
    check(!f3d_display_target_bounds(&list, 0, F3D_WINDOW_WINDOWED, &x, &y, &w, &h), "windowed ignores the display: no bounds");
    check(f3d_display_target_bounds(&list, 0, F3D_WINDOW_BORDERLESS, &x, &y, &w, &h) && x == -1920 && y == 0 && w == 1920 && h == 1080,
          "borderless covers the selected display's bounds");
    check(f3d_display_target_bounds(&list, 1, F3D_WINDOW_FULLSCREEN, &x, &y, &w, &h) && x == 0 && w == 2560 && h == 1440,
          "fullscreen covers the selected display's bounds");
    check(f3d_display_target_bounds(&list, 9, F3D_WINDOW_FULLSCREEN, &x, &y, &w, &h) && x == 0 && w == 2560,
          "a disconnected selection covers the primary");
    F3dDisplayList none{};
    check(!f3d_display_target_bounds(&none, 0, F3D_WINDOW_FULLSCREEN, &x, &y, &w, &h), "no display has no bounds");
}

static void mode_list_is_sorted_without_duplicates()
{
    F3dModeList modes{};
    check(f3d_modes_add(&modes, 1280, 720, 60.0f), "a mode is added");
    check(f3d_modes_add(&modes, 1920, 1080, 60.0f), "a larger mode is added");
    check(f3d_modes_add(&modes, 1920, 1080, 144.0f), "the same size at a higher refresh is added");
    check(f3d_modes_add(&modes, 1920, 1080, 60.2f), "a refresh within half a hertz is the same mode");
    check(!f3d_modes_add(&modes, 0, 1080, 60.0f), "an empty mode is refused");
    check(modes.count == 3, "no duplicate was kept");
    check(modes.mode[0].width == 1920 && modes.mode[0].refresh_hz > 100.0f, "the largest, fastest mode is first");
    check(modes.mode[1].width == 1920 && modes.mode[1].refresh_hz < 100.0f, "the slower mode of the same size follows");
    check(modes.mode[2].width == 1280, "the smaller size is last");
}

static void labels()
{
    const F3dDisplayList list = two_displays();
    char text[64];
    f3d_display_label(&list, 1, text, sizeof text);
    check(std::string(text) == "2: Main Panel", "the label counts from one and names the display");
    f3d_display_label(&list, 5, text, sizeof text);
    check(std::string(text) == "PRIMARY", "a missing display is labelled primary");
}

static void refresh_rates()
{
    check(f3d_refresh_hz(59.96f) == 60, "a CVT 60 Hz mode (Xwayland, gamescope) is 60, not 59");
    check(f3d_refresh_hz(59.94006f) == 60, "a 59.94 Hz television is 60");
    check(f3d_refresh_hz(60.0f) == 60, "an exact 60 Hz mode is 60");
    check(f3d_refresh_hz(119.88f) == 120, "a 119.88 Hz mode is 120");
    check(f3d_refresh_hz(143.98f) == 144, "a 143.98 Hz mode is 144");
    check(f3d_refresh_hz(74.97f) == 75, "a 74.97 Hz mode is 75");
    check(f3d_refresh_hz(50.0f) == 50, "a 50 Hz mode stays 50");
    check(f3d_refresh_hz(0.0f) == 60, "a mode with no rate is taken as 60");
    check(f3d_refresh_hz(-1.0f) == 60, "a negative rate is taken as 60");
    check(f3d_refresh_hz(std::numeric_limits<float>::quiet_NaN()) == 60, "a NaN rate is taken as 60");
    check(f3d_refresh_hz(std::numeric_limits<float>::infinity()) == 60, "an infinite rate is taken as 60");
    check(f3d_refresh_hz(100000.0f) == 60, "an out-of-range rate is taken as 60");
}

int main()
{
    monitor_row_states();
    refresh_rates();
    disconnected_display_falls_back_to_primary();
    stepping_and_bounds();
    mode_list_is_sorted_without_duplicates();
    labels();
    std::puts("f3d_display_model ok");
    return 0;
}
