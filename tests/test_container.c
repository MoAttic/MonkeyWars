/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Container layout (code/ui/n64c_container.c) over 4:3, 16:9, 21:9, 64:9, 9:32 and the refusals. */
#include "ui/n64c_container.h"
#include "test_check.h"
#include <math.h>

static bool near(double a, double b) { return fabs(a - b) < 1e-9; }

static bool within(N64cRect in, N64cRect out)
{
    return in.x0 >= out.x0 - 1e-9 && in.y0 >= out.y0 - 1e-9 && in.x1 <= out.x1 + 1e-9 && in.y1 <= out.y1 + 1e-9;
}

typedef struct {
    const char *name;
    double w, h;
} Shape;

static const Shape shapes[] = {
    {"4:3", 1440, 1080},   {"16:9", 1920, 1080}, {"21:9", 2520, 1080},   {"64:9", 7680, 1080},
    {"9:32", 1080, 3840},  {"square", 1000, 1000}, {"tiny", 9, 7},        {"100K wide", 100000, 1080},
};
#define SHAPES ((int)(sizeof shapes / sizeof *shapes))

static void every_shape(void)
{
    const N64cContainerKind kinds[] = {N64C_CONTAINER_SPLIT_RAIL, N64C_CONTAINER_THREE_COLUMN,
                                       N64C_CONTAINER_FLOATING_PANEL};
    for (int s = 0; s < SHAPES; s++) {
        for (int k = 0; k < 3; k++) {
            N64cContainerLayout l;
            n64c_container_solve(&l, kinds[k], shapes[s].w, shapes[s].h, 0.0);
            Test_Check(l.valid, shapes[s].name);
            const N64cRect unit = {0, 0, 1, 1};
            Test_Check(within(l.safe, unit) && within(l.console, l.safe) && within(l.glass, l.safe), "boxes sit in the window");
            Test_Check((n64c_rect_empty(l.upper_bay) || within(l.upper_bay, l.safe)) &&
                           (n64c_rect_empty(l.lower_bay) || within(l.lower_bay, l.safe)),
                       "bays sit in the safe area");
            Test_Check(l.portrait == (shapes[s].w / shapes[s].h < 0.72), "portrait follows the shape");
        }
    }
}

static void widescreen_centres(void)
{
    N64cContainerLayout l;
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 2520, 1080, 0.0);
    const double cw = (l.console.x1 - l.console.x0) * 2520, ch = (l.console.y1 - l.console.y0) * 1080;
    Test_Check(near(cw / ch, 16.0 / 9.0), "21:9 holds the console at 16:9");
    Test_Check(near(l.console.x0, 1.0 - l.console.x1), "21:9 centres the console");
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 7680, 1080, 0.0);
    Test_Check(near(l.console.x0, 1.0 - l.console.x1) && l.console.x0 > 0.3, "64:9 centres the console with wide backdrop");
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 1440, 1080, 0.0);
    Test_Check((l.console.x1 - l.console.x0) * 1440 <= 1440 - 2 * 43.2 + 1e-6, "4:3 fills the safe width, no extra boxing");
}

static void rail_aspect(void)
{
    N64cContainerLayout l;
    n64c_container_solve(&l, N64C_CONTAINER_THREE_COLUMN, 1920, 1080, 0.0);
    const double rw = (l.left_rail.x1 - l.left_rail.x0) * 1920, rh = (l.left_rail.y1 - l.left_rail.y0) * 1080;
    Test_Check(near(rw / rh, 100.0 / 217.0), "the rail keeps the ROM art aspect");
    Test_Check(near(l.medallion.r * 1920, 0.10 * rw), "the medallion is a 1:1 circle of the rail width");
    Test_Check(l.right_medallion.cx > 0.5 && l.right_medallion.r > 0.0, "three column has a right socket");
    Test_Check(near((l.upper_bay.y0 - l.left_rail.y0) / (l.left_rail.y1 - l.left_rail.y0), 0.060), "upper bay top fraction");
    Test_Check(near((l.right_lower_bay.y1 - l.right_rail.y0) / (l.right_rail.y1 - l.right_rail.y0), 0.935), "right lower bay bottom");
    Test_Check(near(l.glass.x0, l.left_rail.x1) && near(l.glass.x1, l.right_rail.x0), "glass fills between the rails");
    /* a window so wide the 0.29 share binds the rail: console_w * 0.29 < console_h * 100/217 never happens at 16:9, so
     * a narrow safe area does it instead. */
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 1000, 600, 0.0);
    const double w2 = (l.left_rail.x1 - l.left_rail.x0) * 1000, h2 = (l.left_rail.y1 - l.left_rail.y0) * 600;
    Test_Check(near(w2 / h2, 100.0 / 217.0), "a rail kept inside its share keeps the aspect");
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 800, 700, 0.0);
    const double cw = (l.console.x1 - l.console.x0) * 800;
    const double rw3 = (l.left_rail.x1 - l.left_rail.x0) * 800;
    Test_Check(rw3 <= cw * 0.34 + 1e-9, "the rail never exceeds its share of the console");
}

static void floating(void)
{
    N64cContainerLayout l;
    n64c_container_solve(&l, N64C_CONTAINER_FLOATING_PANEL, 1920, 1080, 0.0);
    const double cw = (l.console.x1 - l.console.x0), gw = (l.glass.x1 - l.glass.x0);
    Test_Check(near(gw / cw, 0.66), "landscape panel is 66 percent of the console width");
    Test_Check(near((l.glass.y1 - l.glass.y0) / (l.console.y1 - l.console.y0), 0.86), "and 86 percent of its height");
    Test_Check(l.medallion.r == 0.0 && n64c_rect_empty(l.left_rail), "a panel has no rails or socket");
    n64c_container_solve(&l, N64C_CONTAINER_FLOATING_PANEL, 1080, 3840, 0.0);
    Test_Check(near(l.glass.x0, l.safe.x0) && near(l.glass.x1, l.safe.x1), "portrait panel takes the safe width");
    const double ph = (l.glass.y1 - l.glass.y0) * 3840, sw = (l.safe.x1 - l.safe.x0) * 1080;
    Test_Check(near(ph, sw * 1.48), "9:32 panel height is capped at 1.48 of the safe width");
    n64c_container_solve(&l, N64C_CONTAINER_FLOATING_PANEL, 700, 1000, 0.0);
    const double ph2 = (l.glass.y1 - l.glass.y0) * 1000, sh2 = (l.safe.y1 - l.safe.y0) * 1000;
    Test_Check(near(ph2, sh2 * 0.54), "portrait panel height is 54 percent of safe height when that binds");
}

static void portrait_stack(void)
{
    N64cContainerLayout l;
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 1080, 3840, 0.0);
    Test_Check(l.portrait, "9:32 is portrait");
    const double sh = (l.safe.y1 - l.safe.y0) * 3840;
    Test_Check(near((l.upper_bay.y1 - l.upper_bay.y0) * 3840, 0.28 * sh), "the bay strip is 28 percent of safe height");
    Test_Check(near(l.upper_bay.y0, l.lower_bay.y0) && near(l.upper_bay.x1, l.lower_bay.x0), "two bays side by side");
    Test_Check(near(l.medallion_bar.y0, l.upper_bay.y1), "the medallion bar sits under the strip");
    Test_Check(near(l.glass.y0, l.medallion_bar.y1) && near(l.glass.y1, l.safe.y1), "the glass fills the rest");
    Test_Check(near(l.glass.x0, l.safe.x0) && near(l.glass.x1, l.safe.x1), "at full width");
    Test_Check(near((l.medallion_bar.x1 - l.medallion_bar.x0) * 1080 / ((l.medallion_bar.y1 - l.medallion_bar.y0) * 3840), 111.0 / 34.0),
               "the bar keeps the art aspect");
    n64c_container_solve(&l, N64C_CONTAINER_THREE_COLUMN, 300, 1000, 0.0);
    Test_Check(l.portrait && !n64c_rect_empty(l.medallion_bar), "three column reflows alike");
    /* a short safe height lets the 12 percent cap bind: width 2000, height 3000 is portrait at 0.67 */
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 2000, 3000, 0.0);
    const double bh = (l.medallion_bar.y1 - l.medallion_bar.y0) * 3000, sh2 = (l.safe.y1 - l.safe.y0) * 3000;
    Test_Check(near(bh, 0.12 * sh2), "the bar height is capped at 12 percent of safe height");
}

static void safe_zone(void)
{
    N64cContainerLayout a, b;
    n64c_container_solve(&a, N64C_CONTAINER_SPLIT_RAIL, 1920, 1080, 0.0);
    n64c_container_solve(&b, N64C_CONTAINER_SPLIT_RAIL, 1920, 1080, 0.10);
    Test_Check(near(a.safe.y0 * 1080, 43.2), "the floor inset is 4 percent of the shorter side");
    Test_Check(near(b.safe.y0 * 1080, 108.0), "a larger safe zone wins");
    n64c_container_solve(&b, N64C_CONTAINER_SPLIT_RAIL, 1920, 1080, 9.0);
    Test_Check(!b.valid, "a safe zone held at 50 percent leaves no area");
    n64c_container_solve(&b, N64C_CONTAINER_SPLIT_RAIL, 1920, 1080, -1.0);
    Test_Check(b.valid && near(b.safe.y0 * 1080, 43.2), "a negative safe zone is held at zero");
    n64c_container_solve(&b, N64C_CONTAINER_SPLIT_RAIL, 1920, 1080, NAN);
    Test_Check(b.valid && near(b.safe.y0 * 1080, 43.2), "a NaN safe zone counts as zero");
}

static void refusals(void)
{
    N64cContainerLayout l;
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 0, 100, 0);
    Test_Check(!l.valid, "no width");
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 100, 0, 0);
    Test_Check(!l.valid, "no height");
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, NAN, 100, 0);
    Test_Check(!l.valid, "NaN width");
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 100, INFINITY, 0);
    Test_Check(!l.valid, "infinite height");
}

static void scissor(void)
{
    int s[4];
    N64cContainerLayout l;
    n64c_container_solve(&l, N64C_CONTAINER_SPLIT_RAIL, 1921, 1081, 0.0);
    Test_Check(n64c_container_scissor(l.upper_bay, 1921, 1081, s), "a bay has a scissor");
    Test_Check(s[0] >= l.upper_bay.x0 * 1921 - 1e-9 && s[0] + s[2] <= l.upper_bay.x1 * 1921 + 1e-9, "inward on x");
    Test_Check(s[1] >= l.upper_bay.y0 * 1081 - 1e-9 && s[1] + s[3] <= l.upper_bay.y1 * 1081 + 1e-9, "inward on y");
    Test_Check(!n64c_container_scissor((N64cRect){0.5, 0.5, 0.5, 0.9}, 100, 100, s) && s[2] == 0, "an empty rect answers false");
    Test_Check(!n64c_container_scissor((N64cRect){0, 0, 1, 1}, 0, 100, s), "no width");
    Test_Check(!n64c_container_scissor((N64cRect){0, 0, 1, 1}, 100, 0, s), "no height");
    Test_Check(!n64c_container_scissor((N64cRect){0.501, 0.2, 0.509, 0.9}, 100, 100, s), "a sliver under one pixel wide closes");
    Test_Check(!n64c_container_scissor((N64cRect){0.2, 0.501, 0.9, 0.509}, 100, 100, s), "a sliver under one pixel tall closes");
}

int main(void)
{
    every_shape();
    widescreen_centres();
    rail_aspect();
    floating();
    portrait_stack();
    safe_zone();
    refusals();
    scissor();
    return 0;
}
