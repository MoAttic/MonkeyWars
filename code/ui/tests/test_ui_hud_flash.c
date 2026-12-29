/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The damage, toxic and frozen flash tints and corners keep their numbers in every video mode and view size. */
#include "../../../tests/test_matrix.h"
#include "ui/hud.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
 * @return nonzero when they are within 1e-3
 */
static int near_to(float a, float b) {
    return fabsf(a - b) < 1e-3f;
}

/**
 * Checks the inset and the corner view at every surface size of the matrix.
 */
static void check_every_size(void) {
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const float w = (float)test_matrix_sizes[i].width, h = (float)test_matrix_sizes[i].height;
        const float slack = 1e-5f * (w + h);
        const HudCorner in = hud_flash_corner(0, 0, w, h, 320, 240, -118, -132, 0);
        const float iw = in.right - in.left, ih = in.bottom - in.top;
        check(in.left >= -slack && in.top >= -slack && in.right <= w + slack && in.bottom <= h + slack,
              "the inset stays in the view");
        check(fabsf(iw * 3.0f - ih * 4.0f) <= 4.0f * slack, "the inset keeps 4:3");
        check(fabsf(in.left + in.right - w) <= slack && fabsf(in.top + in.bottom - h) <= slack, "the inset is centred");
        const HudCorner full = hud_flash_corner(0, 0, w, h, 320, 240, -118, -132, 1);
        check(near_to(full.left, 0) && near_to(full.top, 0) && near_to(full.right, w) && near_to(full.bottom, h),
              "corners keep the whole view");
    }
}

/**
 * Checks that the four corners reach both sides of a 4:3, a 16:9, a 21:9 and a portrait target. The HUD maps the 320 by
 * 240 reference view over the whole target, so a reference column is width / 320 target pixels.
 */
static void check_side_edges(void) {
    static const float widths[] = {1440.0f, 1920.0f, 2560.0f, 1080.0f};
    static const float across[] = {-118.0f, 74.0f, 74.0f, -118.0f};
    static const float art_width = 64.0f;
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        const float pixel = widths[i] / 320.0f;
        for (size_t k = 0; k < sizeof across / sizeof across[0]; ++k) {
            const HudCorner at = hud_flash_corner(0, 0, 320, 240, 320, 240, across[k], -132, 1);
            const float left = hud_flash_left(&at, art_width);
            const float edge = across[k] < 0.0f ? left * pixel : (left + art_width * at.sx) * pixel;
            check(near_to(edge, across[k] < 0.0f ? 0.0f : widths[i]), "a corner splat reaches the side of the target");
        }
    }
    const HudCorner left = hud_flash_corner(0, 0, 320, 240, 320, 240, -118, -132, 0);
    const HudCorner right = hud_flash_corner(0, 0, 320, 240, 320, 240, 74, -132, 0);
    check(near_to(hud_flash_left(&left, art_width), 42) && near_to(hud_flash_left(&right, art_width), 234),
          "corners off keeps the cartridge's columns");
}

/**
 * Runs the flash tint and corner checks.
 * @return 0 when every check passes
 */
int main(void) {
    check(hud_damage_tint(128.75f) == 0xfd000080u, "damage tint");
    check(hud_hurt_tint(1, 0) == 0x7dc622fau && hud_hurt_tint(0, 0) == 0x0069b3fau, "toxic and frozen start tints");
    check(hud_hurt_tint(1, 100) == 0xb07614fau && hud_hurt_tint(0, 100) == 0x653f6bfau, "hurt transition");
    const HudCorner corner = hud_flash_corner(240, 120, 240, 120, 480, 240, -118, -132, 1);
    check(near_to(corner.x, 240) && near_to(corner.y, 114), "the side of the panel and the ROM row");
    check(near_to(corner.left, 240) && near_to(corner.right, 480) && near_to(corner.top, 120) &&
              near_to(corner.bottom, 240),
          "the corner names the view it sits in");
    /* The seat cvars: one per seat of the contract, the global switch gates them all. */
    check(strcmp(hud_corners_cvar(0), "r_hudCorners1") == 0 && strcmp(hud_corners_cvar(15), "r_hudCorners16") == 0 &&
              hud_corners_cvar(HUD_CORNER_SEATS) == 0 && hud_corners_cvar(-1) == 0,
          "r_hudCorners1 to r_hudCorners16 name the seats and nothing else");
    check(hud_corners_on(1, 1) && !hud_corners_on(0, 1) && !hud_corners_on(1, 0) && !hud_corners_on(0, 0),
          "a seat draws corners only while the global and the seat switch are on");
    /* Corners off insets a wide view to 4:3, centred, so the flash sits inside the cartridge frame. */
    const HudCorner inset = hud_flash_corner(0, 0, 640, 240, 320, 240, -118, -132, 0);
    check(near_to(inset.left, 160) && near_to(inset.right, 480) && near_to(inset.top, 0) && near_to(inset.bottom, 240),
          "corners off centres the 4:3 inset of a wide view");
    const HudCorner wide = hud_flash_corner(0, 0, 640, 240, 320, 240, -118, -132, 1);
    check(near_to(wide.left, 0) && near_to(wide.right, 640), "corners on keeps the whole view");
    float ix = 0, iy = 0, iw = 240, ih = 480;
    hud_centre_inset(&ix, &iy, &iw, &ih, 4.0f / 3.0f);
    check(near_to(ix, 0) && near_to(iw, 240) && near_to(ih, 180) && near_to(iy, 150), "a tall view insets by height");
    check(hud_frame_rate_for(144, 0) == 144 && hud_frame_rate_for(-1, 0) == -1 &&
              hud_frame_rate_for(144, 1) == HUD_MOVIE_FRAME_RATE && hud_frame_rate_for(-1, 1) == HUD_MOVIE_FRAME_RATE,
          "the counter reads the measured rate and a fixed one while a movie plays");
    check(hud_frame_rate_for(37, 0) == 37 && hud_frame_rate_for(984, 0) == 984 &&
              hud_frame_rate_for(984, 1) == HUD_MOVIE_FRAME_RATE,
          "uneven and fast rates read through");
    check(hud_corners_cvar(INT_MIN) == 0 && hud_corners_cvar(INT_MAX) == 0, "no seat number names a cvar past the table");
    check_every_size();
    check_side_edges();
    puts("ui_hud_flash: ok");
    return 0;
}
