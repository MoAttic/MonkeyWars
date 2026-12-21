/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The damage, toxic and frozen flash corners (sprite 520) keep their proportions in every video mode and view size. */
#include "ui/hud.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void check(int cond, const char *msg) {
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        exit(1);
    }
}

static int near_to(float a, float b) {
    return fabsf(a - b) < 1e-5f;
}

int main(void) {
    const HudCorner small = hud_flash_corner(80, 60, 160, 120, -160, -120);
    const HudCorner large = hud_flash_corner(0, 0, 480, 360, 80, 60);
    const HudCorner wide = hud_flash_corner(0, 0, 640, 240, 80, 60);
    check(near_to(small.x, 80) && near_to(small.y, 60) && near_to(small.sy, 0.75f), "panel origin and scale");
    check(near_to(large.x, 360) && near_to(large.y, 270) && near_to(large.sy, 2.25f), "viewport proportions");
    check(near_to(wide.sx * 1.5f, wide.sy), "wide view preserves art aspect");
    puts("ui_hud_flash: ok");
    return 0;
}
