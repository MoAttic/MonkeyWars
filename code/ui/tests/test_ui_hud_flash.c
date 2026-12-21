/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The damage, toxic and frozen flash tints and corners keep their numbers in every video mode and view size. */
#include "ui/hud.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/**
 * Stops the test with a message when a condition is false.
 * @param cond the condition
 * @param msg what the condition proves
 */
static void check(int cond, const char *msg) {
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        exit(1);
    }
}

/**
 * Compares two floats to a tolerance.
 * @param a the first value
 * @param b the second value
 * @return nonzero when they are within 1e-5
 */
static int near_to(float a, float b) {
    return fabsf(a - b) < 1e-5f;
}

/**
 * Runs the flash tint and corner checks.
 * @return 0 when every check passes
 */
int main(void) {
    check(hud_damage_tint(128.75f) == 0xfd000080u, "damage tint");
    check(hud_hurt_tint(1, 0) == 0x7dc622fau && hud_hurt_tint(0, 0) == 0x0069b3fau, "toxic and frozen start tints");
    check(hud_hurt_tint(1, 100) == 0xb07614fau && hud_hurt_tint(0, 100) == 0x653f6bfau, "hurt transition");
    const HudCorner corner = hud_flash_corner(240, 120, 240, 120, 480, 240, -118, -132);
    check(near_to(corner.x, 271.5f) && near_to(corner.y, 114), "ROM offsets in lower right panel");
    check(near_to(corner.left, 240) && near_to(corner.right, 480) && near_to(corner.top, 120) &&
              near_to(corner.bottom, 240),
          "the corner names the view it sits in");
    check(hud_frame_rate_for(144, 0) == 144 && hud_frame_rate_for(-1, 0) == -1 &&
              hud_frame_rate_for(144, 1) == HUD_MOVIE_FRAME_RATE && hud_frame_rate_for(-1, 1) == HUD_MOVIE_FRAME_RATE,
          "the counter reads the measured rate and a fixed one while a movie plays");
    puts("ui_hud_flash: ok");
    return 0;
}
