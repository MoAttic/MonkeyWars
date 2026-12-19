/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The console shade math (code/ui/n64c_shade.c). */
#include "ui/n64c_shade.h"
#include "test_check.h"
#include <math.h>

static bool near(double a, double b) { return fabs(a - b) < 1e-9; }

int main(void)
{
    double c[3];
    n64c_shade_backdrop(0.0, 0.0, c);
    Test_Check(near(c[0], 24.0 / 255.0) && near(c[1], 22.0 / 255.0) && near(c[2], 21.0 / 255.0), "centre is the brightest obsidian");
    n64c_shade_backdrop(1.0, 1.0, c);
    Test_Check(c[0] < 10.0 / 255.0 && c[0] > 6.0 / 255.0, "corners fall toward black");
    Test_Check(near(n64c_shade_vignette(0, 0), 1.0), "vignette is 1 at the centre");
    Test_Check(n64c_shade_vignette(1, 0) < n64c_shade_vignette(0.5, 0), "vignette falls with distance");

    Test_Check(near(n64c_shade_scan_bands(1000.0), 110.0), "a tall glass has 110 bands");
    Test_Check(near(n64c_shade_scan_bands(200.0), 84.0), "a shorter glass limits to 42 percent of its height");
    Test_Check(near(n64c_shade_scan_bands(10.0), 24.0), "a tiny glass keeps 24 bands");

    const double rock[3] = {1.0, 1.0, 1.0};
    double g[3];
    n64c_shade_amber_glass(0.75 / 110.0, 1000.0, 0.0, rock, g);
    Test_Check(near(g[0], 0.52 * 0.55) && near(g[1], 0.40 * 0.55) && near(g[2], 0.22 * 0.55), "a trough band tints rock amber");
    n64c_shade_amber_glass(0.25 / 110.0, 1000.0, 1.0, rock, g);
    Test_Check(g[0] > 0.52 * 0.55 && g[0] <= 1.0, "a crest band adds the glow");
    const double bright[3] = {5.0, 5.0, 5.0};
    n64c_shade_amber_glass(0.25 / 110.0, 1000.0, 1.0, bright, g);
    Test_Check(near(g[0], 1.0) && near(g[1], 1.0) && near(g[2], 1.0), "output is held at 1.0");
    const double dark[3] = {-5.0, -5.0, -5.0};
    n64c_shade_amber_glass(0.75 / 110.0, 1000.0, 0.0, dark, g);
    Test_Check(near(g[0], 0.0), "output is held at 0.0");

    Test_Check(near(n64c_shade_sheen(0.0, 0.0, 0.0), 0.30), "the sheen peaks at 0.30");
    Test_Check(n64c_shade_sheen(1.0, 1.0, 0.0) < 0.001, "the sheen is narrow");
    Test_Check(near(n64c_shade_pulse(0.0), 0.55) && n64c_shade_pulse(M_PI / 2.0 / 3.4) > 0.99, "the pulse breathes about 0.55");
    return 0;
}
