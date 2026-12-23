/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu panel skin: crisp multi texel CRT scanline bands, a bright amber rim along the top and darker vertical shading,
 * so the box reads as scanline glass under linear filtering at any window size. */
#include "mwui_theme.h"
#include "skin_pixels.h"
#include <stdio.h>
#include <stdlib.h>

static int g_checks;
static int g_failures;

static void check(int cond, const char *msg) {
    ++g_checks;
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

enum { W = 64, H = 64, SHADOW = 5, CENTRE_TOP = 8, CENTRE_ROWS = 48, GLOW_LUMA = 65 };
static uint8_t g_px[W * H * 4];

static const uint8_t *at(int x, int y) {
    return g_px + 4 * ((size_t)y * W + (size_t)x);
}

static int luma(int x, int y) {
    const uint8_t *p = at(x, y);
    return p[0] + p[1] + p[2];
}

int main(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, MWUI_SKIN_PANEL);
    check(spec && spec->width == W && spec->height == H, "the panel skin is 64 by 64 texels");
    check(skin_pixels(theme, MWUI_SKIN_PANEL, g_px, sizeof g_px) == sizeof g_px, "the panel renders");

    /* The bands: down the tiled centre column every whole run of one brightness is several texels, never one. */
    int runs = 0, shortest = 1000, run = 1, started = 0;
    for (int y = CENTRE_TOP + 1; y < CENTRE_TOP + CENTRE_ROWS - 2; ++y) {
        if ((luma(32, y) > GLOW_LUMA) == (luma(32, y - 1) > GLOW_LUMA)) {
            ++run;
        } else {
            if (started) { /* the first run is cut by the top of the cell */
                shortest = run < shortest ? run : shortest;
                ++runs;
            }
            started = 1;
            run = 1;
        }
    }
    check(runs >= 12, "the centre shows many scanline bands");
    check(shortest >= 3, "no band is thinner than 3 texels, so none blurs away under linear filtering");
    check(luma(32, CENTRE_TOP) == luma(32, CENTRE_TOP + 6) && luma(32, CENTRE_TOP + 3) == luma(32, CENTRE_TOP + 9),
          "the pattern repeats every two bands, which divides the 48 texel tiled cell");
    check(luma(32, CENTRE_TOP) != luma(32, CENTRE_TOP + 3), "a dark band and a glow band alternate");
    check((CENTRE_ROWS % 6) == 0, "the tiled cell holds a whole number of band pairs");

    /* The rim: bright opaque amber along the top. */
    const uint8_t *rim = at(32, 0);
    check(rim[3] == 255 && rim[0] > 200 && rim[0] > rim[1] && rim[1] > rim[2], "the top edge is a bright amber rim");
    check(at(32, 1)[0] == rim[0], "the rim is two texels thick");
    check(at(32, 4)[0] < 100, "under the rim the glass is dark again");

    /* The shading: the foot is darker than the same band higher up, and the vertical edges darker than the middle. */
    check(luma(32, H - SHADOW - 1) < luma(32, H - SHADOW - 1 - 6), "the foot of the glass is shaded darker");
    check(luma(1, 30) < luma(32, 30) && luma(W - SHADOW - 2, 30) < luma(32, 30), "the vertical edges are shaded darker");

    /* The glass is translucent and the soft drop shadow at the right is kept. */
    check(at(32, 20)[3] > 100 && at(32, 20)[3] < 200, "the glass stays translucent");
    check(at(W - SHADOW, 30)[3] > at(W - 1, 30)[3] && at(W - 1, 30)[3] > 0, "the soft drop shadow at the right is kept");
    printf("panel_skin: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
