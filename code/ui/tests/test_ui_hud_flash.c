/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The damage, toxic and frozen flash corners (sprite 520) keep their proportions in every video mode and view size. */
#include "ui/hud.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void check(int cond, const char *msg) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        exit(1);
    }
}

static int near_to(float a, float b) {
    return fabsf(a - b) < 1e-5f;
}

int main(void) {
    /* The low resolution mode: the layout factor is 1, the corner is 1 wide and 1.5 tall. */
    check(near_to(hud_flash_width_scale(1.0f, 1.0f), 1.0f) && near_to(hud_flash_height_scale(1.0f, 1.0f), 1.5f),
          "low resolution corner is 1 by 1.5");
    /* The high resolution mode: the layout factor is 1.5, the corner is 1.5 wide and 2.25 tall, the same proportions. */
    check(near_to(hud_flash_width_scale(1.0f, 1.5f), 1.5f) && near_to(hud_flash_height_scale(1.0f, 1.5f), 2.25f),
          "high resolution corner is 1.5 by 2.25");
    /* A split screen panel halves the view scale: the proportions hold. */
    check(near_to(hud_flash_width_scale(0.5f, 1.5f), 0.75f) && near_to(hud_flash_height_scale(0.5f, 1.5f), 1.125f),
          "split screen corner is 0.75 by 1.125");
    /* The width over the height is 1 over 1.5 for every mode and view scale. */
    const float views[] = {0.25f, 0.5f, 1.0f, 1.333f};
    const float layouts[] = {1.0f, 1.5f};
    for (unsigned v = 0; v < 4; ++v)
        for (unsigned l = 0; l < 2; ++l)
            check(near_to(hud_flash_width_scale(views[v], layouts[l]) * 1.5f, hud_flash_height_scale(views[v], layouts[l])),
                  "the corner keeps its proportions");
    puts("ui_hud_flash: ok");
    return 0;
}
